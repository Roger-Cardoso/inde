"""Keyboard/mouse proof that a Comic draft reaches the portable project.

Run with xvfb-run and dbus-run-session. Only the explicit observer test host
uses phase gates; the normal editor has no artificial delays.
"""
import json
import os
from pathlib import Path
import signal
import sqlite3
import subprocess
import sys
import time

BASE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(BASE))
from ambiente import native_environment

root = Path(sys.argv[1]).absolute()
root.mkdir(parents=True, exist_ok=False)
env = native_environment(root / "profile", BASE)
env.update(GDK_BACKEND="x11", GSK_RENDERER="cairo", GTK_A11Y="none",
           GTK_USE_PORTAL="0", G_DEBUG="fatal-criticals", P5_TRANSPORT_BLOCKS="1",
           XDG_STATE_HOME=str(root / "state"), XDG_DATA_HOME=str(root / "data"),
           XDG_CACHE_HOME=str(root / "cache"))
if not env.get("DISPLAY"):
    raise SystemExit("Use uma tela X11 privada.")
subprocess.run([str(BASE / "build-nativo/inde_project_file_native_tests"),
                str(root / "fixture")], env=env, check=True)
packet = root / "fixture/Projeto-portatil.inde"
observation = root / "widgets.json"
hold, entered = root / "file-task-hold", root / "file-task-entered"
app = manager = log = None
passed = []


def observed():
    try:
        return json.loads(observation.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return {}


def wait(predicate, why, timeout=30):
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        if app.poll() is not None:
            raise RuntimeError(f"Aplicativo encerrou durante {why}: {app.returncode}")
        state = observed()
        if predicate(state):
            return state
        time.sleep(.05)
    raise RuntimeError(why + ": " + json.dumps(observed(), ensure_ascii=False)[:12000])


def input_(*args):
    subprocess.run(["xdotool", *map(str, args)], env=env, check=True,
                   capture_output=True, timeout=10)


def controls(state, label=None, name=None):
    return [c for c in state.get("controls", [])
            if c.get("mapped") and c.get("hittable") and c.get("sensitive")
            and ((label and c.get("label") == label) or
                 (name and c.get("name") == name))]


def click(label=None, name=None):
    state = wait(lambda s: controls(s, label, name), "Controle " + str(label or name))
    control = controls(state, label, name)[0]
    input_("mousemove", "--window", control.get("window", state["window"]),
           control["x"] + control["width"] // 2,
           control["y"] + control["height"] // 2, "click", "1")


def start(tag):
    global app, log
    observation.unlink(missing_ok=True)
    log = (root / (tag + ".log")).open("w")
    app = subprocess.Popen([str(BASE / "build-nativo/inde-especial"),
                            "--arquivo-usabilidade", str(packet), str(observation)],
                           env=env, stdout=log, stderr=log, start_new_session=True)
    state = wait(lambda s: "window" in s, "Janela")
    input_("windowactivate", "--sync", state["window"])


def comic():
    wait(lambda s: not s.get("file_task", {}).get("active") and
         controls(s, label="Criar"), "Projeto disponível")
    click(label="Criar")
    click(label="Comic")
    wait(lambda s: controls(s, label="Exemplo de comic"), "Espaço Comic")


def edit(value):
    click(name="native-comic-text")
    input_("key", "ctrl+a")
    input_("type", "--clearmodifiers", "--delay", "12", value)
    wait(lambda s: any(c.get("value") == value
                       for c in controls(s, name="native-comic-text")), "Fala digitada")


def displayed():
    click(name="native-comic-text")
    tick = observed().get("observer_tick", 0)
    state = wait(lambda s: s.get("observer_tick", 0) > tick, "Fala apresentada")
    return controls(state, name="native-comic-text")[0]["value"]


def gate(phase):
    entered.unlink(missing_ok=True)
    hold.write_text(phase)
    input_("key", "ctrl+s")
    state = wait(lambda s: s.get("file_task", {}).get("active") and
                 s["file_task"].get("phase") == phase and entered.exists(),
                 "Etapa " + phase)
    tick = state["observer_tick"]
    wait(lambda s: s.get("observer_tick", 0) >= tick + 4, "Janela responsiva")


def settled():
    tick = observed().get("observer_tick", 0)
    wait(lambda s: s.get("observer_tick", 0) > tick and
         not s.get("file_task", {}).get("active"), "Operação concluída")


def working():
    for meta in (root / "state").rglob("session.json"):
        value = json.loads(meta.read_text())
        if Path(value["file"]) == packet:
            return meta.parent / value["working"]
    raise RuntimeError("Área privada ausente")


def private_book():
    path = working() / "data/comics.sqlite3"
    if not path.exists():
        return None
    with sqlite3.connect(f"file:{path}?mode=ro", uri=True) as db:
        rows = db.execute("SELECT payload FROM comics").fetchall()
    return json.loads(rows[0][0]) if rows else None


def saved():
    with sqlite3.connect(f"file:{packet}?mode=ro", uri=True) as db:
        seq = db.execute("SELECT seq FROM head").fetchone()[0]
        row = db.execute("SELECT v.kind,v.payload,v.blob_hash FROM entries e "
                         "JOIN record_versions v ON v.id=e.version_id "
                         "WHERE e.seq=? AND e.key='file/data/comics.sqlite3'", (seq,)).fetchone()
        if not row:
            return seq, None
        kind, payload, blob = row
        hashes = json.loads(payload)["chunks"] if kind == "chunked-file" else [blob]
        data = b"".join(db.execute("SELECT data FROM blobs WHERE hash=?", (h,)).fetchone()[0]
                        for h in hashes)
    with sqlite3.connect(":memory:") as db:
        db.deserialize(data)
        rows = db.execute("SELECT payload FROM comics").fetchall()
    return seq, json.loads(rows[0][0]) if rows else None


def check(condition, message):
    if not condition:
        raise AssertionError(message)
    passed.append(message)
    print("INDE-COMIC-CHECK " + message, flush=True)


try:
    with (root / "wm.log").open("w") as output:
        manager = subprocess.Popen(["xfwm4", "--compositor=off"], env=env,
                                   stdout=output, stderr=output)
    time.sleep(.8)
    if manager.poll() is not None:
        raise RuntimeError("Gerenciador privado não iniciou")
    start("create")
    comic()
    initial = saved()
    click(label="Exemplo de comic")
    edit("Fala preservada no arquivo unico.")
    gate("comic")
    click(label="Cancelar salvamento")
    settled()
    hold.unlink()
    check(saved() == initial and private_book() is None and
          displayed() == "Fala preservada no arquivo unico.",
          "Cancelar antes do Comic conserva arquivo, banco e rascunho")

    gate("objects")
    committed = private_book()
    click(label="Cancelar salvamento")
    settled()
    hold.unlink()
    check(committed is not None and saved() == initial and private_book() == committed,
          "Cancelar depois do Comic conserva recibo privado e arquivo anterior")
    gate("objects")
    hold.unlink()
    settled()
    check(saved()[1] == committed and private_book() == committed,
          "Nova tentativa incorpora o Comic completo sem regravar sua revisao")

    edit("Outra fala recuperada depois da interrupcao.")
    before = saved()
    gate("objects")
    interrupted = private_book()
    check(interrupted != committed and saved() == before,
          "Fala recente fica privada antes de confirmar o arquivo")
    os.killpg(app.pid, signal.SIGKILL)
    app.wait(timeout=10)
    log.close()
    hold.unlink()
    start("recover")
    click(label="Retomar o trabalho preservado")
    comic()
    check(displayed() == "Outra fala recuperada depois da interrupcao.",
          "Reabrir recupera o Comic confirmado na area privada")
    gate("objects")
    hold.unlink()
    settled()
    check(saved()[1] == interrupted,
          "Salvar publica o Comic recuperado completo")
    input_("key", "ctrl+q")
    if app.wait(timeout=30) != 0:
        raise RuntimeError("Encerramento normal falhou")
    log.close()
    start("reopen")
    comic()
    check(displayed() == "Outra fala recuperada depois da interrupcao.",
          "Encerrar e reabrir conserva a fala no editor")
    input_("key", "ctrl+q")
    if app.wait(timeout=30) != 0:
        raise RuntimeError("Encerramento final falhou")
    log.close()
    logs = {p.name: p.read_text() for p in root.glob("*.log") if p.name != "wm.log"}
    # A reproducible nonfatal GTK keymap warning also occurs in the existing
    # X11 drivers. Retain and count it explicitly; fail on any other GTK
    # warning or on criticals. This does not certify alternate input methods.
    warnings = {name: [line for line in text.splitlines() if "Gtk-WARNING" in line]
                for name, text in logs.items()}
    (root / "avisos.json").write_text(json.dumps(warnings, ensure_ascii=False, indent=2) + "\n")
    check(not any(marker in text for text in logs.values()
                  for marker in ("Gtk-CRITICAL", "Gdk-CRITICAL", "GLib-GObject-CRITICAL"))
          and all("Can't handle >16bit keyvals" in line
                  for lines in warnings.values() for line in lines),
          "Percurso sem erros criticos ou avisos GTK desconhecidos; keyvals registrados")
    (root / "resultado.json").write_text(json.dumps({"passed": passed}, ensure_ascii=False, indent=2) + "\n")
finally:
    hold.unlink(missing_ok=True)
    if app and app.poll() is None:
        os.killpg(app.pid, signal.SIGKILL)
        app.wait(timeout=10)
    if log and not log.closed:
        log.close()
    if manager and manager.poll() is None:
        manager.terminate()
        manager.wait(timeout=10)
