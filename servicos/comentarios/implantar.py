"""Plano revisável e implantação do Worker, sem segredos nos artefatos públicos."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from urllib.parse import urlsplit
from urllib.request import Request, build_opener, HTTPRedirectHandler

ROOT = Path(__file__).resolve().parent
PRIVATE = Path.home() / ".config/literature/comments-admin.json"


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def origin(text):
    p = urlsplit(text)
    if p.scheme != "https" or not p.hostname or p.username or p.password or p.port or p.path or p.query or p.fragment:
        raise ValueError("Informe uma origem HTTPS sem caminho.")
    return text


def credential(path):
    path = Path(path).expanduser()
    if path.is_symlink() or not path.is_file() or path.stat().st_mode & 0o077:
        raise ValueError("Escolha um arquivo privado regular com permissão 600.")
    if path.resolve().is_relative_to(ROOT):
        raise ValueError("Guarde a credencial fora do serviço e dos arquivos públicos.")
    d = json.loads(path.read_text())
    for key in ("account_id", "worker_name", "database_name", "database_id", "site_origin", "api_url"):
        if not isinstance(d.get(key), str) or not d[key]:
            raise ValueError("Credencial de implantação incompleta: " + key)
    origin(d["site_origin"])
    origin(d["api_url"])
    for key in ("admin_token", "ip_hash_secret", "turnstile_secret_key"):
        if not isinstance(d.get(key), str) or len(d[key]) < (32 if key != "turnstile_secret_key" else 1):
            raise ValueError("Credencial de implantação incompleta.")
    return d


def prepare(folder, private):
    d = credential(private)
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    (folder / "src").mkdir()
    (folder / "migrations").mkdir()
    shutil.copy2(ROOT / "src/worker.mjs", folder / "src/worker.mjs")
    for path in sorted((ROOT / "migrations").glob("*.sql")):
        shutil.copy2(path, folder / "migrations" / path.name)
    config = {"name": d["worker_name"], "account_id": d["account_id"], "main": "src/worker.mjs",
              "compatibility_date": "2026-10-30", "workers_dev": True,
              "vars": {"SITE_ORIGIN": d["site_origin"]},
              "d1_databases": [{"binding": "DB", "database_name": d["database_name"],
                                "database_id": d["database_id"], "migrations_dir": "migrations"}],
              "triggers": {"crons": ["0 3 * * *"]}, "observability": {"enabled": False}}
    (folder / "wrangler.json").write_text(json.dumps(config, indent=2) + "\n")
    files = {str(p.relative_to(folder)): digest(p) for p in sorted(folder.rglob("*")) if p.is_file()}
    plan = {"schema_version": 1, "worker": d["worker_name"], "database_id": d["database_id"],
            "account_id": d["account_id"], "site_origin": d["site_origin"], "api_url": d["api_url"],
            "files": files, "operations": ["apply D1 migrations", "deploy Worker", "verify health and admin"]}
    (folder / "plano.json").write_text(json.dumps(plan, ensure_ascii=False, indent=2) + "\n")
    print(json.dumps({"plano": str(folder / "plano.json"), "worker": plan["worker"],
                      "site_origin": plan["site_origin"], "api_url": plan["api_url"],
                      "plano_sha256": digest(folder / "plano.json")}, ensure_ascii=False))
    return plan


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        raise ValueError("O serviço redirecionou a solicitação; confira a origem.")


def verify(d):
    http = build_opener(NoRedirect())
    results = {}
    for route in ("/v1/health", "/v1/admin/comments?status=pending&limit=1"):
        req = Request(d["api_url"] + route, headers={"User-Agent": "INDE-Comments/1.0",
                      "Origin": d["site_origin"], "Authorization": "Bearer " + d["admin_token"]})
        with http.open(req, timeout=25) as response:
            raw = response.read(2_000_001)
            if len(raw) > 2_000_000:
                raise ValueError("Resposta excessiva.")
            data = json.loads(raw)
            if route == "/v1/health":
                if data.get("service") != "literature-comments" or not data.get("ready") or not data.get("moderation_revision"):
                    raise ValueError("Serviço ainda não pronto para a moderação com revisão.")
                results["health"] = data
            else:
                results["admin_access"] = True
    return results


def wrangler_path():
    explicit = os.environ.get("INDE_WRANGLER")
    if explicit:
        return ["node", str(Path(explicit).resolve())]
    local = ROOT / "node_modules/wrangler/bin/wrangler.js"
    if local.is_file():
        return ["node", str(local)]
    binary = shutil.which("wrangler")
    if binary:
        return [binary]
    raise ValueError("Instale as dependências do serviço com npm install antes de implantar.")


def apply(folder, private, expected):
    folder = Path(folder).resolve()
    if digest(folder / "plano.json") != expected:
        raise ValueError("O plano mudou; revise novamente.")
    plan = json.loads((folder / "plano.json").read_text())
    d = credential(private)
    for key, field in (("worker", "worker_name"), ("database_id", "database_id"), ("account_id", "account_id"),
                       ("site_origin", "site_origin"), ("api_url", "api_url")):
        if plan[key] != d[field]:
            raise ValueError("O destino difere do plano revisado.")
    for name, expected_hash in plan["files"].items():
        p = (folder / name).resolve()
        if not p.is_relative_to(folder) or p.is_symlink() or digest(p) != expected_hash:
            raise ValueError("Artefato de implantação alterado.")
    config = json.loads((folder / "wrangler.json").read_text())
    database = config.get("d1_databases", [])
    if (config.get("name") != d["worker_name"] or config.get("account_id") != d["account_id"]
            or config.get("main") != "src/worker.mjs" or config.get("vars", {}).get("SITE_ORIGIN") != d["site_origin"]
            or len(database) != 1 or database[0].get("binding") != "DB"
            or database[0].get("database_id") != d["database_id"]):
        raise ValueError("A configuração de implantação difere do destino revisado.")
    command = wrangler_path()
    env = dict(os.environ, WRANGLER_SEND_METRICS="false", NODE_USE_ENV_PROXY="1", CI="true")
    for upper, lower in (("HTTPS_PROXY", "https_proxy"), ("HTTP_PROXY", "http_proxy"), ("NO_PROXY", "no_proxy")):
        if env.get(upper):
            env.setdefault(lower, env[upper])
    if Path("/etc/ssl/certs/ca-certificates.crt").is_file():
        env.setdefault("NODE_EXTRA_CA_CERTS", "/etc/ssl/certs/ca-certificates.crt")
    def run(args, input_data=None):
        r = subprocess.run([*command, *args], cwd=folder, env=env, input=input_data, text=True,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
        if r.returncode:
            raise ValueError("Wrangler não confirmou " + args[0] + ". Confira autenticação e conectividade. Segredos não foram exibidos.")
        return r.stdout
    run(["whoami"])
    history = json.loads(run(["deployments", "list", "--json", "--config", str(folder / "wrangler.json")]))
    if not isinstance(history, list):
        raise ValueError("Não foi possível registrar as versões atuais do Worker.")
    previous_deployments = [{"id": row.get("id"), "versions": [
        {"version_id": version.get("version_id"), "percentage": version.get("percentage")}
        for version in row.get("versions", [])]} for row in history[:10]]
    # Export before applying migrations; retain a private recovery copy.
    backup = Path(private).expanduser().parent / (d["worker_name"] + "-antes-inde-" + expected[:12] + ".sql")
    if not backup.exists():
        with tempfile.TemporaryDirectory(dir=backup.parent, prefix=".inde-backup-") as temporary:
            destination = Path(temporary) / "banco.sql"
            run(["d1", "export", "DB", "--remote", "--config", str(folder / "wrangler.json"), "--output", str(destination)])
            destination.chmod(0o600)
            destination.replace(backup)
    elif not (folder / "recibo.json").is_file():
        raise ValueError("Existe cópia privada sem recibo correspondente; confira a tentativa anterior.")
    else:
        previous = json.loads((folder / "recibo.json").read_text())
        if previous.get("plano_sha256") != expected or previous.get("database_backup_sha256") != digest(backup):
            raise ValueError("A cópia privada difere do recibo; preserve-a antes de continuar.")
    receipt = {"schema_version": 1, "plano_sha256": expected, "worker": d["worker_name"], "api_url": d["api_url"],
               "database_backup_sha256": digest(backup), "previous_deployments": previous_deployments,
               "migrations_applied": False, "worker_deployed": False}
    def record():
        (folder / "recibo.json").write_text(json.dumps(receipt, ensure_ascii=False, indent=2) + "\n")
    record()
    run(["d1", "migrations", "apply", "DB", "--remote", "--config", str(folder / "wrangler.json")])
    receipt["migrations_applied"] = True
    record()
    # Secrets are piped to Wrangler, never arguments or public bundle files.
    # Deploy preserves the existing secret bindings; bulk restores the known values.
    run(["deploy", "--config", str(folder / "wrangler.json")])
    run(["secret", "bulk", "--config", str(folder / "wrangler.json")], json.dumps({
        "ADMIN_TOKEN": d["admin_token"], "IP_HASH_SECRET": d["ip_hash_secret"],
        "TURNSTILE_SECRET_KEY": d["turnstile_secret_key"]}))
    receipt["worker_deployed"] = True
    record()
    receipt.update(verify(d))
    record()
    print(json.dumps(receipt, ensure_ascii=False))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("operation", choices=("preparar", "aplicar", "verificar"))
    p.add_argument("--credencial", type=Path, default=PRIVATE)
    p.add_argument("--pasta", type=Path)
    p.add_argument("--plano-sha256")
    a = p.parse_args()
    try:
        if a.operation == "preparar":
            if not a.pasta:
                raise ValueError("Informe --pasta para uma pasta nova.")
            prepare(a.pasta, a.credencial)
        elif a.operation == "aplicar":
            if not a.pasta or not a.plano_sha256:
                raise ValueError("Informe a pasta e o hash do plano revisado.")
            apply(a.pasta, a.credencial, a.plano_sha256)
        else:
            print(json.dumps(verify(credential(a.credencial)), ensure_ascii=False))
    except Exception as e:
        # No raw subprocess output, private JSON or HTTP response is exposed.
        if isinstance(e, ValueError):
            message = str(e)
        else:
            message = type(e).__name__ + ": operação interrompida; confira o acesso ao serviço."
        p.exit(1, message + "\n")


if __name__ == "__main__":
    main()
