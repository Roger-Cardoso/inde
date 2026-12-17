"""Focused, explicitly approved X11 check of planning / attribute-growth links."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import time

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("output", type=Path)
p.add_argument("--demo", type=Path, required=True)
args = p.parse_args()
root = args.output.resolve()
root.mkdir(exist_ok=False, parents=True)
meta = json.loads((args.demo / "catalogo.json").read_text())
packet = root / "Dinamica-vinculada.inde"
shutil.copy2(args.demo / "Catalogo-portatil.inde", packet)
env = native_environment(root / "perfil", REPO)
env.update(DISPLAY=":0", GDK_BACKEND="x11", GSK_RENDERER="cairo", GTK_A11Y="none",
           GTK_USE_PORTAL="0", G_DEBUG="fatal-criticals", XDG_STATE_HOME=str(root / "estado"),
           XDG_DATA_HOME=str(root / "dados"), XDG_CACHE_HOME=str(root / "cache"))
widgets = root / "widgets.json"
app = None
events = []
logs = []


def state():
    try:
        return json.loads(widgets.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return {}


def wait(predicate, message, seconds=30):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None:
            raise RuntimeError("INDE encerrou: " + message)
        if predicate(state()):
            return state()
        time.sleep(.1)
    raise RuntimeError("Tempo excedido: " + message)


def x(*args):
    subprocess.run(["xdotool", *map(str, args)], check=True, env=env, timeout=10)
    time.sleep(.2)


def matching(s, label=None, name=None, prefix=None, usable=True):
    return [c for c in s.get("controls", []) if c.get("mapped")
            and ((label is not None and c["label"] == label)
                 or (name is not None and c["name"] == name)
                 or (prefix is not None and c["label"].startswith(prefix)))
            and (not usable or c.get("sensitive") and c.get("hittable"))]


def click(label=None, name=None, prefix=None):
    for _ in range(24):
        s = state()
        if matching(s, label, name, prefix):
            break
        clipped = matching(s, label, name, prefix, False)
        if not clipped:
            break
        tab = matching(s, name="growth-tab-scenario", usable=False)
        if not tab:
            break
        c = clipped[0]
        middle = tab[0]["y"] + 180
        x("mousemove", "--window", s["window"], c["x"] + c["width"] // 2, middle,
          "click", 5 if c["y"] > middle else 4)
        time.sleep(.35)
    s = wait(lambda s: bool(matching(s, label, name, prefix)), str(label or name or prefix))
    c = matching(s, label, name, prefix)[0]
    x("mousemove", "--window", s["window"], c["x"] + c["width"] // 2,
      c["y"] + c["height"] // 2, "click", 1)


def fill(name, text):
    click(name=name)
    subprocess.run(["xclip", "-selection", "clipboard", "-in"], input=str(text), text=True,
                   check=True, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    x("key", "--delay", 80, "ctrl+a", "ctrl+v", "Tab")
    wait(lambda s: any(c.get("value") == text for c in matching(s, name=name, usable=False)), name)


def select(name, index, value):
    click(name=name)
    x("key", "Home", *(["Down"] * index), "Return", "Tab")
    wait(lambda s: any(c.get("value") == value for c in matching(s, name=name, usable=False)), name + " selecionado")


def snapshot(tag):
    time.sleep(.4)
    s = state()
    (root / (tag + ".json")).write_text(json.dumps(s, ensure_ascii=False, indent=2))
    subprocess.run(["import", "-window", str(s["window"]), str(root / (tag + ".png"))],
                   env=env, check=True, timeout=15)
    print(tag, flush=True)


def checkpoint(text):
    events.append(text)
    (root / "checkpoints.json").write_text(json.dumps(events, ensure_ascii=False, indent=2))


def database():
    for path in (root / "estado").rglob("session.json"):
        s = json.loads(path.read_text())
        if Path(s["file"]) == packet:
            return path.parent / s["working"] / "data/project.sqlite3"
    raise RuntimeError("Área privada não localizada")


def query(sql, params=()):
    with sqlite3.connect("file:" + str(database()) + "?mode=ro", uri=True) as db:
        return db.execute(sql, params).fetchall()


def scenarios():
    return [(row[0], row[1], json.loads(row[2])) for row in query(
        "SELECT id,revision,payload FROM attribute_growth_scenarios ORDER BY revised_at DESC,id")]


def scenario(title):
    return next((r for r in scenarios() if r[2]["title"] == title), None)


def choose_scenario(sid, context=None, all_scenarios=False):
    rows = scenarios()
    if context and not all_scenarios:
        rows = [r for r in rows if r[2]["character"] == context or r[2]["activity_entity"] == context]
    select("growth-scenario-picker", 0 if not sid else 1 + [r[0] for r in rows].index(sid), sid or "")


def start(tag):
    global app
    widgets.unlink(missing_ok=True)
    path = root / (tag + ".log")
    logs.append(path)
    with path.open("w") as log:
        app = subprocess.Popen([str(REPO / "build-nativo/inde-especial"), "--arquivo-usabilidade",
                                str(packet), str(widgets)], env=env, stdout=log, stderr=log,
                               start_new_session=True)
    (root / "app.pid").write_text(str(app.pid))
    wait(lambda s: "window" in s and not s.get("file_task", {}).get("active"), "Projeto aberto")
    x("windowactivate", "--sync", state()["window"])
    wm = subprocess.check_output(["xprop", "-id", str(state()["window"]), "_NET_WM_STATE"], env=env, text=True)
    if "MAXIMIZED" not in wm:
        x("mousemove", "--window", state()["window"], 600, 20, "click", "--repeat", 2, "--delay", 100, 1)
    click("Planejar")


def entity(prefix):
    if not matching(state(), prefix=prefix):
        if matching(state(), "← Voltar aos resultados"):
            click("← Voltar aos resultados")
        else:
            # The area chooser is a GtkMenuButton labelled by its current page.
            for text in ("Plano narrativo", "Personagens e mundo", "Planejamento"):
                if matching(state(), text):
                    click(text)
                    break
            click("Personagens e mundo")
    # Opening the area rebuilds 100 cards; let that layout settle before
    # activating a card (its old allocation may still be in the observation).
    time.sleep(.7)
    for _ in range(3):
        if matching(state(), name="growth-from-planning"):
            break
        click(prefix=prefix)
        time.sleep(.6)
    wait(lambda s: bool(matching(s, name="growth-from-planning")), "Detalhe da entidade")
    click(name="growth-from-planning")
    wait(lambda s: bool(matching(s, name="growth-scenario-picker")), "Dinâmica contextual")


def close_growth():
    click("Fechar")
    wait(lambda s: not matching(s, name="growth-scenario-picker"), "Dinâmica fechada")


def save_packet():
    x("key", "ctrl+s")
    wait(lambda s: not s.get("file_task", {}).get("active") and any(
        "Arquivo único confirmado" in t for t in s.get("labels", [])), "Arquivo confirmado")


def quit_app():
    save_packet()
    x("key", "ctrl+q")
    assert app.wait(timeout=20) == 0


try:
    start("primeira-sessao")
    entity("Ana da Ponte")
    snapshot("01-personagem-planejamento")
    assert any(c.get("value") == meta["ana"] for c in matching(state(), name="growth-character", usable=False))
    choose_scenario(None, meta["ana"])
    fill("growth-title", "Ana vinculada pela interface")
    fill("growth-attribute", "Resistência em serviço")
    fill("growth-activity", "Treino na oficina")
    select("growth-activity-entity", 2 + meta["entities"].index(meta["office"]), meta["office"])
    click("Salvar cenário")
    wait(lambda s: scenario("Ana vinculada pela interface") is not None, "Cenário vinculado salvo")
    linked = scenario("Ana vinculada pela interface")
    assert linked[2]["character"] == meta["ana"] and linked[2]["activity_entity"] == meta["office"]
    snapshot("02-cenario-com-vinculos")
    checkpoint("Criar pelo personagem do planejamento e salvar cenário com personagem e entidade da atividade")
    close_growth()
    quit_app()
    start("segunda-sessao")
    entity("Ana da Ponte")
    choose_scenario(linked[0], meta["ana"])
    assert any(c.get("value") == meta["office"] for c in matching(state(), name="growth-activity-entity", usable=False))
    fill("growth-activity", "Retomada depois de reabrir")
    click(name="growth-tab-parameters")
    click(name="growth-load")
    subprocess.run(["xclip", "-selection", "clipboard", "-in"], input="14", text=True,
                   env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    x("key", "--delay", 80, "ctrl+a", "ctrl+v", "Tab")
    click("Salvar cenário")
    wait(lambda s: scenario("Ana vinculada pela interface")[1] == linked[1] + 1, "Retomada gravada")
    resumed = scenario("Ana vinculada pela interface")
    assert resumed[2]["character"] == meta["ana"] and resumed[2]["activity_entity"] == meta["office"]
    assert resumed[2]["parameters"]["weekly_hours"] == 14
    click(name="growth-tab-scenario")
    snapshot("03-retomada-vinculada")
    checkpoint("Confirmar .inde, reabrir, retomar parâmetros e preservar os dois vínculos")
    close_growth()
    entity("Oficina do Norte")
    choose_scenario(linked[0], meta["office"])
    snapshot("04-retomada-pela-atividade")
    checkpoint("A mesma identidade abre o cenário relacionado a partir da entidade da atividade")
    close_growth()
    entity("Bia do Vale")
    choose_scenario(None, meta["bia"])
    fill("growth-title", "Externos pela interface")
    fill("growth-attribute", "Disciplina externa")
    select("growth-character", 1, "external")
    fill("growth-external-character-name", "Lia de outro caderno")
    fill("growth-external-character-source", "Caderno externo / Lia")
    select("growth-activity-entity", 1, "external")
    fill("growth-external-activity-name", "Guilda das Dunas externa")
    fill("growth-external-activity-source", "Notas de outro projeto / Guilda")
    count = query("SELECT count(*) FROM entities")[0][0]
    click("Salvar cenário")
    wait(lambda s: scenario("Externos pela interface") is not None, "Referências externas gravadas")
    external = scenario("Externos pela interface")
    assert not external[2]["character"] and not external[2]["activity_entity"]
    assert query("SELECT count(*) FROM entities")[0][0] == count
    snapshot("05-externos-sem-cadastro")
    checkpoint("Referências externas explícitas salvas sem criar entidades nem conservar os vínculos locais anteriores")
    close_growth()
    quit_app()
    start("terceira-sessao")
    entity("Bia do Vale")
    click("Mostrar todos os cenários do Projeto")
    choose_scenario(external[0], meta["bia"], True)
    assert any(c.get("value") == "Lia de outro caderno" for c in matching(state(), name="growth-external-character-name", usable=False))
    fill("growth-external-activity-source", "Notas externas revisadas após reabrir")
    click("Salvar cenário")
    wait(lambda s: scenario("Externos pela interface")[1] == external[1] + 1, "Externo retomado")
    assert scenario("Externos pela interface")[2]["external_activity"]["source"] == "Notas externas revisadas após reabrir"
    snapshot("06-externos-reabertos")
    checkpoint("Reabrir e continuar com nomes e origens externos; opção Todos mantém acesso fora do contexto local")
    close_growth()
    quit_app()
    for log in logs:
        text = log.read_text()
        assert not any(token in text for token in ("CRITICAL", "WARNING", "without a transient parent")), text
    (root / "resultado.json").write_text(json.dumps({"passed": True, "global_round": "deferred", "checks": events}, ensure_ascii=False, indent=2))
except Exception as error:
    (root / "interrupcao.txt").write_text(str(error) + "\n")
    if state().get("window"):
        snapshot("interrupcao")
    raise
