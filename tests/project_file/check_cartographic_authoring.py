"""Manual, explicitly approved X11 regression for cartographic authorship.

Requires the synthetic two-Project demo produced by inde_region_authoring_tests
and packed as Origem-portatil.inde / Destino-portatil.inde. Never use authorial Projects.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import time
import zlib

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("output", type=Path)
parser.add_argument("--demo", type=Path, required=True)
parser.add_argument("--maps-root", type=Path, required=True)
args = parser.parse_args()
root = args.output.resolve()
root.mkdir(parents=True, exist_ok=False)
demo = args.demo.resolve()
source = root / "Origem-interface.inde"
target = root / "Destino-interface.inde"
shutil.copy2(demo / "Origem-portatil.inde", source)
shutil.copy2(demo / "Destino-portatil.inde", target)
env = native_environment(root / "profile", REPO)
env.update(DISPLAY=":0", GDK_BACKEND="x11", GSK_RENDERER="cairo", GTK_A11Y="none",
           GTK_USE_PORTAL="0", G_DEBUG="fatal-criticals", XDG_STATE_HOME=str(root / "state"),
           XDG_DATA_HOME=str(root / "data"), XDG_CACHE_HOME=str(root / "cache"),
           INDE_CARTOGRAPHY_MODELS_ROOT=str(args.maps_root.resolve()))
widgets = root / "widgets.json"
events = []
app = None
current = None
logs = []


def state():
    try:
        return json.loads(widgets.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return {}


def wait(predicate, reason, seconds=30):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None:
            raise RuntimeError("INDE encerrou: " + reason)
        if predicate(state()):
            return state()
        time.sleep(.1)
    raise RuntimeError("Tempo excedido: " + reason)


def x(*args):
    subprocess.run(["xdotool", *map(str, args)], env=env, check=True, timeout=10)
    time.sleep(.18)


def controls(s, label=None, name=None):
    return [c for c in s.get("controls", []) if c.get("mapped") and c.get("hittable")
            and c.get("sensitive") and ((label is not None and c["label"] == label)
                                       or (name is not None and c["name"] == name))]


def click(label=None, name=None):
    # The region inspector is deliberately scrollable. Reveal a known mapped
    # control before clicking it, without invoking any application handler.
    for _ in range(24):
        s = state()
        visible = controls(s, label, name)
        if visible and not (visible[0].get("x", 0) > 1450 and visible[0]["y"] > 850):
            break
        candidates = [c for c in s.get("controls", []) if c.get("mapped")
                      and c.get("sensitive") and c.get("x", 0) > 1450
                      and ((label is not None and c["label"] == label)
                           or (name is not None and c["name"] == name))]
        if not candidates:
            break
        x("mousemove", "--window", s["window"], 1800, 850,
          "click", 5 if candidates[0]["y"] > 500 else 4)
        time.sleep(.35)
    s = wait(lambda s: bool(controls(s, label, name)), str(label or name))
    c = controls(s, label, name)[0]
    x("mousemove", "--window", c.get("window", s["window"]),
      c["x"] + c["width"] // 2, c["y"] + (10 if c.get("role") == "expander" else c["height"] // 2), "click", 1)


def scroll_panel_to(name):
    for _ in range(18):
        if controls(state(), name=name):
            return
        s = state()
        x("mousemove", "--window", s["window"], 1800, 850, "click", 5)
    raise RuntimeError("Campo fora do painel: " + name)


def paste(value):
    subprocess.run(["xclip", "-selection", "clipboard", "-in"], input=str(value), text=True,
                   env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    x("key", "--delay", 100, "ctrl+a", "ctrl+v")


def fill(name, value):
    click(name=name)
    paste(value)


def snapshot(tag):
    time.sleep(.4)
    s = state()
    (root / (tag + ".json")).write_text(json.dumps(s, ensure_ascii=False, indent=2))
    windows = {s["window"], *[c["window"] for c in s["controls"] if c.get("window") and c.get("mapped")]}
    for window in windows:
        suffix = "" if window == s["window"] else "-" + str(window)
        subprocess.run(["import", "-window", str(window), str(root / (tag + suffix + ".png"))],
                       env=env, check=True, timeout=15)
    print(tag, flush=True)


def checkpoint(name, **details):
    events.append({"check": name, **details})
    (root / "checkpoints.json").write_text(json.dumps(events, ensure_ascii=False, indent=2))


def database():
    for path in (root / "state").rglob("session.json"):
        meta = json.loads(path.read_text())
        if Path(meta["file"]) == current:
            return path.parent / meta["working"] / "data/project.sqlite3"
    raise RuntimeError("Área privada do Projeto não localizada")


def query(sql, params=()):
    with sqlite3.connect(f"file:{database()}?mode=ro", uri=True) as db:
        return db.execute(sql, params).fetchall()


def regions():
    return query("SELECT id,name FROM unified_regions ORDER BY id")


def feature(name):
    rows = query("SELECT f.id,f.entity_id,f.name,f.note,g.data FROM unified_features f "
                 "JOIN unified_regions r ON r.id=f.region_id JOIN unified_geometries g "
                 "ON g.id=f.geometry_id WHERE r.name=?", (name,))
    assert len(rows) == 1, rows
    row = rows[0]
    return {"id": row[0], "entity": row[1], "name": row[2], "note": row[3],
            "paths": json.loads(zlib.decompress(row[4]))}


def ready():
    wait(lambda s: not s.get("cartography", {}).get("busy", True), "Mapa pronto", 45)


def start(packet, tag):
    global app, current
    current = packet
    widgets.unlink(missing_ok=True)
    logpath = root / (tag + ".log")
    logs.append(logpath)
    log = logpath.open("w")
    app = subprocess.Popen([str(REPO / "build-nativo/inde-especial"), "--arquivo-usabilidade",
                            str(packet), str(widgets)], env=env, stdout=log, stderr=log,
                           start_new_session=True)
    (root / "app.pid").write_text(str(app.pid))
    wait(lambda s: "window" in s and not s.get("file_task", {}).get("active"), "Abertura do .inde")
    x("windowactivate", "--sync", state()["window"])
    x("mousemove", "--window", state()["window"], 600, 20, "click", "--repeat", 2, "--delay", 100, 1)
    click("Mapas")
    ready()


def save_and_close():
    x("key", "ctrl+s")
    wait(lambda s: not s.get("file_task", {}).get("active") and any(
        "Arquivo único confirmado" in label for label in s.get("labels", [])), "Confirmação do .inde")
    x("key", "ctrl+q")
    assert app.wait(timeout=20) == 0


def native(label):
    click(label)
    s = wait(lambda s: bool(controls(s, "Cancelar")), "Seletor nativo")
    c = controls(s, "Cancelar")[0]
    x("windowactivate", "--sync", c["window"])
    dialog = next(d for d in s["native_dialogs"] if d["window"] == c["window"])
    assert dialog["parent"] == s["window"] and dialog["modal"]
    return c["window"]


def choose_path(path, button):
    x("key", "ctrl+l")
    paste(path)
    wait(lambda s: any(c.get("value") == str(path) and c.get("mapped") for c in s["controls"]), "Caminho exato")
    if button == "Preparar região":
        # GTK's Recent page does not commit a typed location when its accept
        # button takes focus. Activate the location entry itself.
        x("key", "Return")
    else:
        click(button)
    wait(lambda s: not s.get("native_dialogs"), "Seletor encerrado")


def import_package(path):
    native("Importar região…")
    choose_path(path, "Preparar região")
    wait(lambda s: bool(controls(s, "Criar região no Projeto")), "Prévia de importação")


try:
    start(source, "origem")
    before = regions()
    click("Nova região…")
    click("Cancelar")
    assert regions() == before
    checkpoint("Cancelar criação não altera as regiões")
    click("Nova região…")
    click("Criar região")
    wait(lambda s: any("Nome, dimensões" in text for text in s["labels"]), "Recusa do nome vazio")
    assert regions() == before
    fill("region-name", "Região criada na interface")
    click("Criar região")
    wait(lambda s: not controls(s, "Criar região"), "Criação confirmada")
    ready()
    snapshot("01-regiao-nova")
    assert len(regions()) == len(before) + 1
    click("Novo elemento…")
    fill("region-feature-name", "Ponto autoral da interface")
    click("Criar elemento")
    ready()
    wait(lambda s: bool(s.get("cartography", {}).get("selected")), "Elemento selecionado")
    original = feature("Região criada na interface")
    assert original["entity"] is None
    click("Coordenadas e vértices")
    scroll_panel_to("region-edit-x")
    fill("region-edit-x", "61")
    x("key", "Tab")
    click("Aplicar coordenadas")
    ready()
    assert feature("Região criada na interface")["paths"][0][0][0] == 61000
    click("Desfazer traçado")
    ready()
    assert feature("Região criada na interface")["paths"] == original["paths"]
    click("Refazer traçado")
    ready()
    changed = feature("Região criada na interface")
    assert changed["paths"][0][0][0] == 61000
    snapshot("02-elemento-editado")
    checkpoint("Criar elemento sem entidade, editar coordenada, desfazer e refazer")
    # Drag the observed selected vertex with actual pointer events.
    c = state()["cartography"]
    px = round(c["canvas_x"] + c["vertex_x"])
    py = round(c["canvas_y"] + c["vertex_y"])
    x("mousemove", "--window", state()["window"], px, py, "mousedown", 1,
      "mousemove", "--window", state()["window"], px + 24, py + 12, "mouseup", 1)
    ready()
    dragged = feature("Região criada na interface")
    assert dragged["paths"] != changed["paths"]
    snapshot("03-arraste-autoral")
    checkpoint("Arraste de vértice gravado pela interface")
    package = root / "Regiao-da-interface.inde-regiao"
    native("Transferir região…")
    choose_path(package, "Guardar pacote")
    wait(lambda s: package.exists() and bool(controls(s, "Fechar")), "Pacote exportado")
    snapshot("04-pacote-guardado")
    click("Fechar")
    checkpoint("Transferir região produz pacote autocontido", sha256=hashlib.sha256(package.read_bytes()).hexdigest())
    # The atlas works from the real read-only archive in this synthetic Project.
    click("Mapa real")
    wait(lambda s: any("Mapa real pronto" in text for text in s["labels"]), "Atlas carregado", 45)
    x("mousemove", "--window", state()["window"], 500, 500, "click", 1)
    x("key", "plus", "plus", "plus")
    wait(lambda s: any("Mapa real pronto" in text for text in s["labels"]), "Zoom do atlas", 45)
    before = regions()
    click("Criar região deste recorte…")
    wait(lambda s: bool(controls(s, "Criar região no Projeto")), "Preparação do recorte")
    snapshot("05-preparacao-recorte")
    assert regions() == before
    click("Cancelar")
    assert regions() == before
    click("Criar região deste recorte…")
    fill("region-name", "Recorte autoral da interface")
    click("Criar região no Projeto")
    wait(lambda s: not controls(s, "Criar região no Projeto"), "Recorte confirmado")
    ready()
    assert len(regions()) == len(before) + 2
    flags = query("SELECT frozen,parent_id FROM unified_regions WHERE name=? AND frozen=0", ("Recorte autoral da interface",))
    assert len(flags) == 1 and flags[0][0] == 0 and flags[0][1]
    view = json.loads(query("SELECT payload FROM unified_views WHERE world_id=(SELECT p.world_id "
                            "FROM unified_placements p JOIN unified_regions r ON r.id=p.region_id "
                            "WHERE r.name=? AND r.frozen=0)", ("Recorte autoral da interface",))[0][0])
    camera = state()["cartography"]
    for observed, saved in (("longitude", "lon"), ("latitude", "lat"), ("zoom", "zoom")):
        # The observation JSON rounds display numbers; persisted geometry is
        # checked separately and exactly through the read-only SQLite queries.
        assert abs(camera[observed] - view[saved]) <= max(1., abs(view[saved])) * 1e-6, (camera, view)
    snapshot("06-recorte-editavel")
    click("Ver região")
    ready()
    snapshot("06b-enquadrar-regiao")
    checkpoint("Atlas: preparar e cancelar sem escrita; confirmar cria referência e região editável")
    save_and_close()
    checkpoint("Confirmar .inde da origem e encerrar normalmente")
    start(target, "destino")
    before = regions()
    native("Importar região…")
    click("Cancelar")
    wait(lambda s: not s.get("native_dialogs"), "Importação cancelada")
    assert regions() == before
    import_package(package)
    assert regions() == before
    click("Cancelar")
    assert regions() == before
    import_package(package)
    fill("region-name", "Região recebida na interface")
    click("Criar região no Projeto")
    wait(lambda s: not controls(s, "Criar região no Projeto"), "Região importada")
    ready()
    received = feature("Região recebida na interface")
    assert received["paths"] == dragged["paths"] and received["name"] == dragged["name"]
    assert received["id"] != dragged["id"]
    snapshot("07-regiao-importada")
    checkpoint("Destino: cancelar seleção/prévia sem escrita e importar com nova identidade e geometria exata")
    entities = query("SELECT id FROM entities ORDER BY id")
    before = regions()
    import_package(demo / "Vale.inde-regiao")
    fill("region-name", "Vínculo decidido na interface")
    click("Criar região no Projeto")
    wait(lambda s: any("Confirme como tratar os vínculos" in text for text in s["labels"]), "Confirmação de vínculos exigida")
    assert regions() == before
    snapshot("08-vinculos-pendentes")
    click("Importar os nomes e a geometria sem vincular às entidades do outro Projeto")
    click("Criar região no Projeto")
    wait(lambda s: not controls(s, "Criar região no Projeto"), "Vínculos explicitados")
    ready()
    assert query("SELECT id FROM entities ORDER BY id") == entities
    assert feature("Vínculo decidido na interface")["entity"] is None
    snapshot("09-vinculos-explicitos")
    checkpoint("Vínculos do outro Projeto exigem decisão explícita; nenhuma entidade criada ou vinculada")
    save_and_close()
    start(target, "destino-reaberto")
    assert feature("Região recebida na interface")["paths"] == dragged["paths"]
    snapshot("10-destino-reaberto")
    save_and_close()
    checkpoint("Destino confirmado e reaberto com a região e o traçado preservados")
    for path in logs:
        text = path.read_text()
        assert not any(token in text for token in ("CRITICAL", "WARNING", "without a transient parent")), text
    (root / "resultado.json").write_text(json.dumps({"passed": True, "global_round": "deferred", "checks": events}, ensure_ascii=False, indent=2))
except Exception as error:
    (root / "interrupcao.txt").write_text(str(error) + "\n")
    if state().get("window"):
        snapshot("interrupcao")
    raise
