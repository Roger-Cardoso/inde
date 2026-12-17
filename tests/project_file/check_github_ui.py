"""X11 focal do widget compartilhado: login, destino, revisão, cancelar, enviar e reabrir."""
import argparse
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import time
from urllib.request import urlopen

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment
from x11_close import close_window
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path); p.add_argument('--project', type=Path, required=True); p.add_argument('--provider', type=Path, required=True)
a = p.parse_args(); root = a.output.resolve(); project = a.project.resolve()
env = native_environment(root / 'perfil', REPO)
env.pop('INDE_SERVICES_DEMO_CONFIG', None)
env.update(INDE_GITHUB_DEMO_CONFIG=str(a.provider.resolve()), GDK_BACKEND='x11', GSK_RENDERER='cairo', GTK_USE_PORTAL='0', GTK_A11Y='none', G_DEBUG='fatal-criticals')
config = json.loads(a.provider.read_text()); widgets = root / 'widgets.json'; events = []
log = (root / 'studio.log').open('w')
app = None; wm = None

def launch():
    widgets.unlink(missing_ok=True)
    return subprocess.Popen([str(REPO / 'build-nativo/inde_github_studio'), str(project), str(widgets)], env=env, stdout=log, stderr=log)

def state():
    try: return json.loads(widgets.read_text())
    except (OSError, json.JSONDecodeError): return {}

def wait(test, message, seconds=45):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None: raise RuntimeError('Studio encerrou: ' + message)
        s = state()
        if test(s): return s
        time.sleep(.1)
    raise RuntimeError('Tempo excedido: ' + message)

def x(*args):
    subprocess.run(['xdotool', *map(str, args)], check=True, env=env, timeout=10); time.sleep(.25)

def click(label=None, name=None):
    def controls(s):
        return [c for c in s.get('controls', []) if c.get('mapped') and c.get('sensitive') and c.get('hittable') and ((label and c.get('label') == label) or (name and c.get('name') == name))]
    s = wait(lambda s: bool(controls(s)), label or name); c = controls(s)[0]
    x('mousemove', '--window', s['window'], c['x'] + c['width'] // 2, c['y'] + c['height'] // 2, 'click', 1)

def caption(fragment):
    return wait(lambda s: not s.get('busy', True) and any(fragment in t for t in s.get('labels', [])), fragment)

def status():
    with urlopen(config['status'], timeout=10) as r: return json.load(r)

def site():
    with sqlite3.connect('file:' + str(project / 'data/publicacao.sqlite3') + '?mode=ro', uri=True) as db:
        return json.loads(db.execute('SELECT payload FROM sites').fetchone()[0])

def snapshot(tag):
    subprocess.run(['import', '-window', str(state()['window']), str(root / (tag + '.png'))], check=True, env=env, timeout=15)
    print(tag, flush=True)

def check(text):
    events.append(text); (root / 'checkpoints.json').write_text(json.dumps(events, ensure_ascii=False, indent=2))

try:
    # A dedicated Xvfb display is used by the test command; no user's window is closed.
    wm = subprocess.Popen(['xfwm4', '--replace'], env=env, stdout=log, stderr=log)
    app = launch(); wait(lambda s: 'window' in s, 'Janela'); x('windowactivate', '--sync', state()['window'])
    click(name='github-tab'); click('Conectar ao GitHub'); caption('Conta conectada.')
    click('Carregar repositórios'); caption('Escolha o repositório e a branch')
    click('Autorizar repositórios'); caption('serviço local fictício')
    click('Carregar branches'); caption('branches')
    click('Usar este destino no Site'); caption('Destino GitHub salvo')
    saved = site(); assert saved['repository'] == 'autoria/site' and saved['branch'] == 'main' and saved['destination'] == 'github', saved
    check('Conta fictícia conectada e destino GitHub salvo no Site pelo painel nativo'); snapshot('01-destino-vinculado')
    click(name='publication-catalog-tab'); click('Preparar Site'); caption('Site gerado e conferido')
    click('Comparar com GitHub'); caption('Confira o destino e as mudanças'); snapshot('02-comparacao')
    before = status(); click('Enviar versão revisada'); snapshot('02-confirmacao-acessivel'); click('Cancelar')
    wait(lambda s: not any(c.get('mapped') and c.get('label') == 'Cancelar' for c in s.get('controls', [])), 'Confirmação cancelada')
    assert status()['writes'] == before['writes']; assert status()['heads'] == before['heads']
    check('Cancelar a confirmação não escreve objetos nem altera a branch')
    click('Enviar versão revisada'); click('Confirmar'); caption('Recibo do GitHub'); snapshot('03-envio-confirmado')
    after = status(); assert after['heads']['autoria/site'] != before['heads']['autoria/site']
    assert all(after['outside_publication'].get(k) == v for k, v in before['outside_publication'].items())
    click('Consultar implantação'); caption('Site publicado')
    check('Envio confirmado cria commit Git local real, preserva arquivos externos e consulta implantação fictícia')
    click(name='github-tab'); click('Desconectar este computador'); caption('Sessão removida')
    assert site()['repository'] == 'autoria/site'
    click('Carregar repositórios'); caption('Conecte este computador ao GitHub')
    check('Desconexão remove a sessão local e preserva o destino do Site')
    close_window(env['DISPLAY'], state()['window']); assert app.wait(timeout=20) == 0
    app = launch(); wait(lambda s: 'window' in s, 'Reabertura'); click(name='github-tab'); caption('Destino salvo: autoria/site')
    assert site()['repository'] == 'autoria/site'; snapshot('04-reabertura')
    close_window(env['DISPLAY'], state()['window']); assert app.wait(timeout=20) == 0
    check('Projeto reaberto com repo/branch persistidos, sem depender da sessão desconectada')
    log.flush(); output = (root / 'studio.log').read_text(); assert not any(t in output for t in ['Gtk-CRITICAL', 'GLib-GObject-CRITICAL', 'without a transient parent']), output
    (root / 'resultado.json').write_text(json.dumps({'passed': True, 'synthetic': True, 'git_objects': 'real local', 'remote_mutations': False, 'global_round': 'deferred', 'checks': events}, ensure_ascii=False, indent=2))
except Exception as error:
    (root / 'interrupcao.txt').write_text(repr(error) + '\n')
    if app and app.poll() is None and state().get('window'): snapshot('interrupcao')
    raise
finally:
    if app and app.poll() is None:
        if state().get('window'): close_window(env['DISPLAY'], state()['window'])
        try: app.wait(timeout=10)
        except subprocess.TimeoutExpired: app.terminate(); app.wait(timeout=10)
    if wm:
        wm.terminate(); wm.wait(timeout=10)
    log.close()
