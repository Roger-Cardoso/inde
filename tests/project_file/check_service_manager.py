"""Approved X11 smoke: real native UI; explicit demo or production login-only mode."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment
from x11_close import close_window
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path)
p.add_argument('--provider', type=Path)
p.add_argument('--real-login-only', action='store_true')
p.add_argument('--stored-login-only', action='store_true')
p.add_argument('--profile', type=Path)
p.add_argument('--real-reconnect', type=Path)
a = p.parse_args()
root = a.output.resolve()
root.mkdir(parents=True, exist_ok=False)
env = native_environment(a.profile.resolve() if a.profile else root / 'perfil', REPO)
env.update(DISPLAY=os.environ.get('DISPLAY',':0'), GDK_BACKEND='x11', GSK_RENDERER='cairo', GTK_USE_PORTAL='0',
           GTK_A11Y='none', G_DEBUG='fatal-criticals', XDG_DATA_HOME=str(root / 'dados'),
           XDG_CACHE_HOME=str(root / 'cache'), XDG_STATE_HOME=str(root / 'estado'))
if a.real_login_only or a.stored_login_only or a.real_reconnect:
    env.pop('INDE_SERVICES_DEMO_CONFIG', None)
    site = 'https://literatura.roger.cardoso.nom.br'
    if a.real_reconnect:
        service_config=json.loads(a.real_reconnect.read_text())
        site=service_config['site_origin']
else:
    assert a.provider
    env['INDE_SERVICES_DEMO_CONFIG'] = str(a.provider.resolve())
    site = json.loads(a.provider.read_text())['site_origin']
config = root / 'site-ficticio.json'
config.write_text(json.dumps({'site_origin': site, 'api_url': service_config['api_url'] if a.real_reconnect else ''}))
widgets = root / 'widgets.json'
with (root / 'studio.log').open('w') as log:
    app = subprocess.Popen([str(REPO / 'build-nativo/inde_services_studio'), str(config), str(widgets)],
                           env=env, stdout=log, stderr=log, start_new_session=True)
(root / 'app.pid').write_text(str(app.pid))
def state():
    try:
        return json.loads(widgets.read_text())
    except (OSError, json.JSONDecodeError):
        return {}
def wait(test, message, seconds=60):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None:
            raise RuntimeError('Studio encerrou: ' + message)
        s = state()
        if test(s):
            return s
        time.sleep(.15)
    raise RuntimeError('Tempo excedido: ' + message)
def x(*args):
    subprocess.run(['xdotool', *map(str, args)], check=True, env=env, timeout=10)
    time.sleep(.25)
def click(label=None, name=None):
    def controls(s):
        return [c for c in s.get('controls', []) if c.get('mapped') and c.get('sensitive')
                and c.get('hittable') and ((label and c.get('label') == label)
                                          or (name and c.get('name') == name))]
    s = wait(lambda s: bool(controls(s)), label or name)
    c = controls(s)[0]
    x('mousemove', '--window', s['window'], c['x'] + c['width'] // 2,
      c['y'] + c['height'] // 2, 'click', 1)
def caption(fragment, seconds=60):
    return wait(lambda s: not s.get('busy', True)
                and any(fragment in t for t in s.get('labels', [])), fragment, seconds)
def snapshot(tag):
    s = state()
    subprocess.run(['import', '-window', str(s['window']), str(root / (tag + '.png'))],
                   check=True, env=env, timeout=15)
try:
    s = wait(lambda s: 'window' in s, 'Janela')
    x('windowactivate', '--sync', s['window'])
    x('windowmove', '--sync', s['window'], 0, 0)
    snapshot('01-instalacao-limpa')
    click(label='Verificar ambiente')
    caption('Ambiente pronto para conectar serviços.')
    snapshot('01b-ambiente-conferido')
    click(label='Carregar contas' if a.stored_login_only else 'Conectar à Cloudflare')
    if a.real_login_only:
        (root / 'aguardando-autorizacao.json').write_text(json.dumps({'waiting': True}))
    caption('Conta carregada.' if a.stored_login_only else 'Conta conectada.', 300 if (a.real_login_only or a.real_reconnect) else 60)
    snapshot('02-conta-conectada')
    if a.real_reconnect:
        x('windowactivate','--sync',state()['window'])
        click(label='Localizar serviço existente')
        caption('Confira o serviço')
        click(label='Preparar reconexão')
        wait(lambda s: any('Confira o destino' in t for t in s.get('labels', [])), 'Plano de reconexão')
        snapshot('03-reconexao-em-revisao')
        click(label='Confirmar plano')
        caption('Conexão pronta para o Site.')
        click(name='comments-tab')
        click(label='Conectar moderação')
        caption('0 comentário(s) carregado(s)')
        snapshot('04-reconexao-real')
    if not a.real_login_only and not a.stored_login_only and not a.real_reconnect:
        click(name='services-worker-name')
        x('type', '--clearmodifiers', '--', 'inde-comments-demo-ui')
        click(label='Preparar instalação')
        wait(lambda s: any('Confira o destino' in t for t in s.get('labels', [])), 'Plano')
        snapshot('03-plano')
        click(label='Cancelar plano')
        caption('Plano cancelado')
        click(label='Preparar instalação')
        wait(lambda s: any('Confira o destino' in t for t in s.get('labels', [])), 'Plano')
        click(label='Confirmar plano')
        caption('Conexão pronta para o Site.')
        saved = json.loads(config.read_text())
        assert saved['api_url'].startswith('http://127.0.0.1:') and saved['public_key']
        snapshot('04-conexao-injetada')
        click(name='comments-tab')
        click(label='Conectar moderação')
        caption('0 comentário(s) carregado(s)')
        snapshot('05-moderacao')
        click(name='services-tab')
        click(label='Desconectar Cloudflare')
        caption('Conta Cloudflare desconectada.')
        click(name='comments-tab')
        click(label='Conectar moderação')
        caption('0 comentário(s) carregado(s)')
        snapshot('06-moderacao-sem-login-cloudflare')

    close_window(env['DISPLAY'], state()['window'])
    assert app.wait(timeout=20) == 0
    log = (root / 'studio.log').read_text()
    assert not any(t in log for t in ['CRITICAL', 'WARNING']), log
    result = {'passed': True, 'real_oauth': bool(a.real_login_only or a.stored_login_only or a.real_reconnect),
              'stored_session': a.stored_login_only,
              'control_plane_emulated': not (a.real_login_only or a.stored_login_only or a.real_reconnect),
              'production_resources_changed': False, 'test_device_registered':bool(a.real_reconnect), 'global_round': 'deferred',
              'checks': ['open', 'stored_authorization' if a.stored_login_only else 'authorization', 'normal_close'] if (a.real_login_only or a.stored_login_only) else
              ['open', 'local_environment_check', 'PKCE', 'plan_cancel', 'install_confirm', 'Site_connection', 'moderation', 'moderation_after_cloud_logout', 'normal_close']}
    if a.real_reconnect: result['checks']=['clean_profile','real_oauth','existing_service','new_device_credential','real_moderation_read','targeted_normal_close']
    (root / 'resultado.json').write_text(json.dumps(result, indent=2))
    print(json.dumps(result), flush=True)
except Exception as error:
    (root / 'interrupcao.txt').write_text(str(error))
    raise
finally:
    if app.poll() is None:
        app.terminate()
        try:
            app.wait(timeout=10)
        except subprocess.TimeoutExpired:
            app.kill()
            app.wait()
