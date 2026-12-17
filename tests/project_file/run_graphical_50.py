"""Run 50 checks through the real GTK application on isolated X11 displays."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

from graphical_checkpoints import PREFIX

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]

# The order follows the checkpoints in each driver. A failure blocks later
# checks in that scenario only, so the other scenarios still get a fresh run.
CASES = {
    "session": [
        ("S01", "Abrir e editar um .inde", "Abrir o projeto fictício, entrar no Documento composto e digitar."),
        ("S02", "Digitação antes de Salvar", "Conferir que a edição privada não altera a revisão externa a cada tecla."),
        ("S03", "Salvar pelo teclado", "Usar Ctrl+S e conferir o texto no banco incorporado ao arquivo."),
        ("S04", "Copiar conteúdo e histórico", "Criar cópia integral na interface e comparar texto e total de estados."),
        ("S05", "Retomar texto anterior", "Escolher um estado anterior no histórico e conferir o conteúdo publicado."),
        ("S06", "Conservar revisão posterior", "Conferir que a revisão anterior à retomada ainda consta no histórico."),
        ("S07", "Caminho em Recentes", "Conferir que Recentes registra o arquivo escolhido em vez da área privada."),
        ("S08", "Retomar após interrupção", "Reabrir após interromper a sessão e conferir o rascunho recuperado."),
        ("S09", "Salvar rascunho recuperado", "Confirmar pela interface e conferir a publicação do texto recuperado."),
        ("S10", "Continuar em cópia com rascunho", "Adotar uma cópia com o rascunho atual e conferir a origem preservada."),
        ("S11", "Primeiro Documento em novo arquivo", "Criar .inde e Documento pela interface, digitar e salvar."),
        ("S12", "Abrir salvo e guardar rascunho", "Escolher o estado salvo e conferir a área preservada com o rascunho."),
    ],
    "confirmation": [
        ("C01", "Janela responsiva ao salvar", "Observar o loop gráfico avançar enquanto a leitura do arquivo está suspensa."),
        ("C02", "Escrita pausada durante confirmação", "Conferir que os parágrafos ficam indisponíveis durante a operação."),
        ("C03", "Cancelar salvamento em leitura", "Cancelar pela interface e conferir arquivo original e rascunho em tela."),
        ("C04", "Cancelar depois do limite", "Conferir o botão de cancelamento indisponível quando a publicação é selada."),
        ("C05", "Retirar pedido de saída", "Pedir saída durante a confirmação e voltar a permanecer no editor."),
        ("C06", "Repetir salvamento cancelado", "Repetir e confirmar uma única nova revisão com o texto mais recente."),
        ("C07", "Interromper antes do COMMIT", "Interromper o processo, reabrir e conferir revisão anterior e rascunho preservado."),
        ("C08", "Fechar janela ocupada", "Usar Alt+F4 durante o salvamento e conferir a saída após publicação."),
        ("C09", "Sair preservando após falha", "Induzir falha de acesso ao destino, sair preservando e reabrir o rascunho."),
        ("C10", "Fechar só o projeto", "Usar Ctrl+Shift+W e aguardar a saída do editor pela confirmação assíncrona."),
    ],
    "operations": [
        ("O01", "Cancelar primeira abertura", "Cancelar durante a conferência e ficar sem projeto vinculado."),
        ("O02", "Carregamento nativo da abertura", "Observar a janela responsiva com o botão de cancelar selado e sem adoção antecipada."),
        ("O03", "Repetir abertura cancelada", "Abrir novamente, entrar no Documento e conferir o nome do arquivo na janela."),
        ("O04", "Cancelar consulta ao histórico", "Cancelar a listagem e conferir conteúdo, revisão e vínculo anteriores."),
        ("O05", "Paginar histórico longo", "Navegar entre as duas páginas de um histórico fictício com 108 estados."),
        ("O06", "Cancelar validação da retomada", "Cancelar durante o carregamento nativo do estado e conservar a cabeça anterior."),
        ("O07", "Retomar estado válido", "Retomar a revisão escolhida e conferir uma nova revisão com o texto esperado."),
        ("O08", "Retomar o próprio estado", "Selecionar o estado atual e conferir que a operação não duplica a revisão."),
        ("O09", "Cancelar cópia integral", "Cancelar antes da publicação e conferir destino ausente e origem ativa."),
        ("O10", "Selar publicação da cópia", "Chegar à confirmação com destino ainda ausente e cancelamento indisponível."),
        ("O11", "Publicar cópia integral", "Concluir a cópia, conservar o vínculo da origem e comparar o total de estados."),
        ("O12", "Cancelar cópia do estado atual", "Cancelar a preparação e conferir que a origem fica ativa sem criar destino."),
        ("O13", "Adotar cópia do estado atual", "Conservar a origem durante o carregamento e depois adotar a cópia com o texto esperado."),
        ("O14", "Cancelar criação", "Cancelar a criação e conservar o projeto anterior sem publicar arquivo novo."),
        ("O15", "Criar e adotar arquivo", "Carregar o domínio do novo arquivo antes de substituir o vínculo anterior."),
        ("O16", "Cancelar troca de projeto", "Cancelar a abertura de outro .inde e manter o atual na janela."),
        ("O17", "Sair durante carregamento nativo", "Pedir saída durante a carga, observar a janela responder e conferir encerramento sem erros GTK."),
    ],
    "preparation": [
        ("P01", "Cancelar preparação da Escrita", "Cancelar com a escrita pausada e conservar o texto em memória e a revisão externa."),
        ("P02", "Cancelar etapa de metadados", "Cancelar enquanto a janela responde e conferir arquivo e texto preservados."),
        ("P03", "Aguardar SQLite sem travar a janela", "Reservar o banco nativo, observar a interface responder e concluir após liberar o banco."),
        ("P04", "Cancelar confirmação de objetos", "Retirar o pedido de saída, cancelar objetos e conferir o texto e o arquivo anteriores à publicação."),
        ("P05", "Repetir confirmação de objetos", "Salvar novamente e conferir a revisão com o texto mais recente."),
        ("P06", "Confirmar objetos sem alteração", "Salvar outra vez e conferir que a revisão interna dos objetos não mudou."),
        ("P07", "Cancelar recibo após desfazer", "Desfazer até o Documento salvo, chegar à etapa de recuperação e cancelar sem publicar."),
        ("P08", "Confirmar recibo após desfazer", "Repetir e conferir o recibo privado atualizado com o conteúdo principal preservado."),
        ("P09", "Normalizar journal interrompido", "Reabrir o journal sob controle do SQLite e conferir os registros preservados."),
        ("P10", "Recuperar entre Escrita e objetos", "Interromper a sessão após a Escrita nativa e confirmar o conteúdo recuperado no .inde."),
        ("P11", "Falhar antes de preservar a Escrita", "Provocar uma falha na preparação, verificar editor aberto e salvar após corrigir a condição."),
    ],
}

NOT_RUN = "Não executado"
PASSED = "Passou"
FAILED = "Falhou"
XVFB_OPTIONS = "-screen 0 1440x1000x24 -nolisten tcp"


def command_missing():
    commands = ("Xvfb", "xvfb-run", "xauth", "xdotool", "xclip", "xfwm4",
                "xdpyinfo", "dbus-run-session")
    return [command for command in commands if shutil.which(command) is None]


def write_table(path, states, notes):
    lines = [
        "# INDE - 50 testes gráficos do arquivo .inde", "",
        "Os casos usam projetos fictícios e entrada real de teclado e mouse em GTK.",
        "Cada aprovação depende do ponto de verificação correspondente. "
        "Uma interrupção deixa os casos dependentes sem execução.", "",
    ]
    counts = [sum(value == state for value in states.values())
              for state in (PASSED, FAILED, NOT_RUN)]
    lines += [f"**{counts[0]} passaram · {counts[1]} falharam · "
              f"{counts[2]} não executados**", ""]
    lines += [f"- {note}" for note in notes]
    lines += ["", "| Teste | Descrição | Resultado |", "| --- | --- | --- |"]
    for cases in CASES.values():
        for case, name, description in cases:
            lines.append(f"| {case} — {name} | {description} | {states[case]} |")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def run_scenario(scenario, cases, root, states):
    folder = root / scenario
    log = root / f"{scenario}.log"
    env = dict(os.environ, P5_TRANSPORT_BLOCKS="1")
    env.pop("P5_NATIVE_DEBUG", None)
    env.pop("PYTHONOPTIMIZE", None)
    command = ["xvfb-run", "-a", "-e", str(root / f"{scenario}-xvfb.log"),
               "-s", XVFB_OPTIONS,
               "dbus-run-session", "--", sys.executable,
               str(HERE / f"test_native_{scenario}.py"), str(folder)]
    with log.open("w", encoding="utf-8") as output:
        result = subprocess.run(command, cwd=REPO, env=env,
                                stdout=output, stderr=subprocess.STDOUT)
    expected = [case[0] for case in cases]
    observed = []
    for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith(PREFIX):
            observed.extend(json.loads(line[len(PREFIX):]))
    if observed != expected[:len(observed)]:
        return f"{scenario}: checkpoints inconsistentes em {log.name}."
    for case in observed:
        states[case] = PASSED
    if result.returncode:
        if len(observed) < len(expected) and (folder / "widgets.json").exists():
            states[expected[len(observed)]] = FAILED
        stop = f" antes de {expected[len(observed)]}" if len(observed) < len(expected) else " após o último caso"
        return f"{scenario}: execução interrompida{stop}. Consulte {log.name}."
    if observed != expected or not (folder / "resultado.json").is_file():
        return f"{scenario}: faltam checkpoints ou o resultado final em {log.name}."
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="nova pasta para logs e relatório")
    args = parser.parse_args()
    root = args.output.absolute()
    root.mkdir(parents=True, exist_ok=False)
    report = root / "resultado.md"
    cases = [case for group in CASES.values() for case, _, _ in group]
    if len(cases) != 50 or len(set(cases)) != 50:
        raise RuntimeError("A bateria precisa conter 50 testes distintos")
    states = dict.fromkeys(cases, NOT_RUN)
    notes = []
    missing = command_missing()
    binaries = [name for name in ("inde-especial", "inde_project_file",
                                   "inde_project_file_native_tests")
                if not os.access(REPO / "build-nativo" / name, os.X_OK)]
    if missing:
        notes.append(f"Execução gráfica bloqueada. Comandos indisponíveis: {', '.join(missing)}.")
        if os.environ.get("DISPLAY") and shutil.which("xdpyinfo"):
            error = display_error(["xdpyinfo"], timeout=5)
            if error:
                (root / "display.log").write_text(error, encoding="utf-8")
                notes.append("O display da sessão também está inacessível. Consulte display.log.")
    if binaries:
        notes.append(f"Alvos CMake ainda indisponíveis: {', '.join(binaries)}.")
    if not notes:
        server_log = root / "xvfb.log"
        error = display_error(
            ["xvfb-run", "-a", "-e", str(server_log), "-s", XVFB_OPTIONS, "xdpyinfo"],
            timeout=20,
        )
        if error:
            (root / "display.log").write_text(error, encoding="utf-8")
            notes.append("O display X11 privado não abriu. Consulte display.log e xvfb.log.")
    blocked = bool(notes)
    write_table(report, states, notes)
    if not blocked:
        for scenario, group in CASES.items():
            print(f"Executando {scenario} ({len(group)} casos)…", flush=True)
            issue = run_scenario(scenario, group, root, states)
            if issue:
                notes.append(issue)
            write_table(report, states, notes)
    print(report)
    return 2 if blocked else int(bool(notes) or any(s != PASSED for s in states.values()))


def display_error(command, timeout):
    try:
        probe = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return f"O display não respondeu em {timeout} s.\n"
    if probe.returncode:
        return (probe.stderr + probe.stdout) or f"A consulta ao display saiu com código {probe.returncode}.\n"
    return None


if __name__ == "__main__":
    sys.exit(main())
