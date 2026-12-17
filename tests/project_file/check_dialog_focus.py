"""Focused X11 regression: native CSV dialogs, focus return and internal atlas.

Run only with explicit access to the chosen desktop. Uses a copy of a synthetic
fixture and an isolated XDG profile. This is not the global graphical round.
"""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import shutil
import re
import subprocess
import sys
import time

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("output", type=Path)
parser.add_argument("--fixture", type=Path, required=True)
parser.add_argument("--binary", type=Path, default=REPO / "build-nativo/inde-especial")
parser.add_argument("--baseline", action="store_true")
parser.add_argument("--baseline-case", choices=("complete", "regimes"), default="complete")
parser.add_argument("--skip-export", action="store_true")
parser.add_argument("--maps-root", type=Path, help="Pasta existente dos seis pacotes (somente leitura)")
args = parser.parse_args()
root = args.output.resolve()
root.mkdir(parents=True, exist_ok=False)
packet = root / "Projeto-dialogos.inde"
shutil.copy2(args.fixture, packet)
env = native_environment(root / "profile", REPO)
env.update(DISPLAY=":0", GDK_BACKEND="x11", GSK_RENDERER="cairo", GTK_A11Y="none",
           GTK_USE_PORTAL="0", G_DEBUG="fatal-criticals", XDG_STATE_HOME=str(root / "state"),
           XDG_DATA_HOME=str(root / "data"), XDG_CACHE_HOME=str(root / "cache"))
widgets = root / "widgets.json"
log = (root / "gdb.log").open("w")
command = ["gdb", "-q", "-batch", "-ex", "set pagination off", "-ex", "run",
           "-ex", "thread apply all bt 24", "--args", str(args.binary.resolve()),
           "--arquivo-usabilidade", str(packet), str(widgets)]
app = subprocess.Popen(command, env=env, stdout=log, stderr=log, start_new_session=True)
(root / "gdb.pid").write_text(str(app.pid))
events = []


def state():
    try:
        return json.loads(widgets.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return {}


def wait(predicate, reason, seconds=20):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if app.poll() is not None:
            raise RuntimeError("Aplicação/depurador encerrou: " + reason)
        if predicate(state()):
            return state()
        time.sleep(.1)
    raise RuntimeError("Tempo excedido: " + reason)


def x(*command):
    subprocess.run(["xdotool", *map(str, command)], env=env, check=True, timeout=10)
    time.sleep(.15)


def controls(s, label):
    return [c for c in s.get("controls", []) if c.get("label") == label
            and c.get("mapped") and c.get("sensitive") and c.get("hittable")]


def click(label):
    s = wait(lambda s: bool(controls(s, label)), label)
    c = controls(s, label)[0]
    x("mousemove", "--window", c.get("window", s["window"]),
      c["x"] + c["width"] // 2, c["y"] + c["height"] // 2, "click", 1)


def xy(px, py):
    x("mousemove", "--window", state()["window"], px, py, "click", 1)


def paste(value):
    subprocess.run(["xclip", "-selection", "clipboard", "-in"], input=str(value), text=True,
                   env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    x("key", "--delay", 100, "ctrl+a", "ctrl+v")


def snapshot(tag):
    time.sleep(.3)
    s = state()
    (root / (tag + ".json")).write_text(json.dumps(s, ensure_ascii=False, indent=2))
    subprocess.run(["import", "-window", str(s["window"]), str(root / (tag + ".png"))],
                   env=env, check=True, timeout=15)
    for w in {c["window"] for c in s.get("controls", []) if c.get("window") and c.get("mapped")}:
        if w != s["window"]:
            subprocess.run(["import", "-window", str(w), str(root / f"{tag}-{w}.png")],
                           env=env, check=True, timeout=15)
    print(tag, flush=True)
    return s


def checkpoint(tag, **details):
    events.append({"check": tag, **details})
    (root / "checkpoints.json").write_text(json.dumps(events, ensure_ascii=False, indent=2))


def growth():
    x("key", "F10")
    xy(1710, 762)
    wait(lambda s: "Dinâmica de atributo" in s.get("labels", []), "Dinâmica aberta")


def chooser(label, tag):
    click(label)
    s = wait(lambda s: bool(controls(s, "Cancelar")), "Seletor aberto")
    w = controls(s, "Cancelar")[0]["window"]
    x("windowactivate", "--sync", w)
    snapshot(tag)
    if not args.baseline:
        dialog = next(d for d in s["native_dialogs"] if d["window"] == w)
        assert dialog["parent"] == s["window"] and dialog["modal"], dialog
        checkpoint(tag + " — pai/modal", dialog=dialog)
    return w


def returned_focus(name, tag):
    s = wait(lambda s: not s.get("native_dialogs") and any(
        node["name"] == name for node in s.get("focus_path", [])), "Foco devolvido a " + name)
    active = int(subprocess.check_output(["xdotool", "getactivewindow"], env=env, text=True))
    assert active == s["window"], (active, s["window"])
    snapshot(tag)
    checkpoint(tag, focus_path=s["focus_path"], active_window=active)


try:
    wait(lambda s: "window" in s and not s.get("file_task", {}).get("active"), "Janela inicial", 30)
    x("windowactivate", "--sync", state()["window"])
    x("mousemove", "--window", state()["window"], 600, 20, "click", "--repeat", 2, "--delay", 100, 1)
    time.sleep(.5)
    growth()
    if args.baseline_case == "regimes":
        xy(780, 378)
    else:
        xy(860, 378)
        for py, value in [(439, "Diagnostico foco GTK"), (502, "Resistencia"),
                          (633, "Atividade sintetica")]:
            xy(700, py)
            paste(value)
        click("Salvar cenário")
        wait(lambda s: "Cenário salvo no Projeto." in s.get("labels", []), "Cenário salvo")
        xy(1010, 681)
        paste("2000")
        x("key", "Tab")
        click("Descartar rascunho")
        xy(780, 378)
        click("Adicionar regime")
        click("Retirar regime")
        click("Descartar rascunho")
    snapshot("01-dinamica")
    if not args.skip_export:
        chooser("Exportar CSV…", "02-csv-aberto")
        destination = root / "curva.csv"
        x("key", "ctrl+l")
        paste(destination)
        x("key", "Return")
        wait(lambda s: destination.exists() and "Curva exportada." in s.get("labels", []), "CSV gravado")
        snapshot("03-csv-confirmado")
        checkpoint("CSV confirmado")
        if not args.baseline:
            returned_focus("attribute-growth-export", "03a-foco-csv-confirmado")
    click("Fechar")
    wait(lambda s: "Dinâmica de atributo" not in s.get("labels", []), "Formulário fechado")
    time.sleep(1)
    snapshot("04-formulario-fechado")
    checkpoint("Formulário fechado após exportar")
    if args.baseline:
        raise RuntimeError("A sequência mínima não reproduziu a falha")
    growth()
    before_csv = hashlib.sha256(destination.read_bytes()).hexdigest()
    for key in ("mouse", "Escape"):
        chooser("Exportar CSV…", "05-csv-cancelar-" + key)
        if key == "mouse":
            click("Cancelar")
        else:
            x("key", "Escape")
        returned_focus("attribute-growth-export", "06-csv-foco-" + key)
        assert hashlib.sha256(destination.read_bytes()).hexdigest() == before_csv
    click("Fechar")
    wait(lambda s: "Dinâmica de atributo" not in s.get("labels", []), "Dinâmica fechada")
    for px, tag in ((685, "parametros"), (780, "regimes"), (860, "cenario")):
        growth()
        xy(px, 378)
        click("Fechar")
        wait(lambda s: "Dinâmica de atributo" not in s.get("labels", []), "Fechar aba " + tag)
        time.sleep(.5)
        checkpoint("Fechamento limpo da aba " + tag)
    click("Mapas")
    click("Mapa real")
    wait(lambda s: any("Mapa real pronto" in text for text in s.get("labels", [])), "Atlas interno carregado", 60)
    assert not controls(state(), "Localizar acervo real…")
    snapshot("07-atlas-interno-sem-seletor")
    checkpoint("Atlas interno carregado sem seletor externo")
    rows = list(csv.DictReader(destination.open()))
    assert len(rows) == 1001 and rows[0]["Hora"] == "0" and rows[-1]["Hora"] == "1000"
    checkpoint("CSV preservado", samples=len(rows), sha256=before_csv)
    x("key", "ctrl+q")
    app.wait(timeout=15)
    log.flush()
    diagnostics = (root / "gdb.log").read_text()
    assert "exited normally" in diagnostics
    assert not re.search(r"CRITICAL|WARNING|received signal|without a transient parent", diagnostics), diagnostics[-3000:]
    checkpoint("Encerramento normal")
    (root / "resultado.json").write_text(json.dumps({"passed": True, "global_round": "deferred",
        "binary_sha256": hashlib.sha256(args.binary.read_bytes()).hexdigest(), "checks": events},
        ensure_ascii=False, indent=2))
except Exception as error:
    (root / "interrupcao.txt").write_text(str(error) + "\n")
    if args.baseline:
        try:
            app.wait(timeout=8)
        except subprocess.TimeoutExpired:
            pass
        text = (root / "gdb.log").read_text()
        if "gtk_window_get_focus" in text and "SIGTRAP" in text:
            print("Reprodução capturada com pilha em", root / "gdb.log", flush=True)
            sys.exit(0)
    raise
