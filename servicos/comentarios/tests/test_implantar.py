import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

spec=importlib.util.spec_from_file_location('implantar',Path(__file__).resolve().parents[1]/'implantar.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)

class DeploymentTests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.root=Path(self.tmp.name)
  self.private=self.root/'credencial.json'
  self.data={'account_id':'1'*32,'worker_name':'inde-test-comments','database_name':'inde-test-comments',
             'database_id':'12345678-1234-1234-1234-123456789abc','site_origin':'https://demo.example',
             'api_url':'https://comments.example','admin_token':'TEST-ADMIN-'+('a'*40),'ip_hash_secret':'TEST-IP-'+('b'*40),'turnstile_secret_key':'TEST-SECRET-TURNSTILE'}
  self.private.write_text(json.dumps(self.data));self.private.chmod(0o600)
  self.folder=self.root/'plano'
  with contextlib.redirect_stdout(io.StringIO()):module.prepare(self.folder,self.private)
 def test_plan_contains_no_secrets_and_has_exact_hashes(self):
  plan=json.loads((self.folder/'plano.json').read_text())
  for name,digest in plan['files'].items():self.assertEqual(module.digest(self.folder/name),digest)
  raw=''.join(p.read_text() for p in self.folder.rglob('*') if p.is_file())
  for field in ['admin_token','ip_hash_secret','turnstile_secret_key']:self.assertNotIn(self.data[field],raw)
 def test_reject_changed_plan_before_remote(self):
  with self.assertRaisesRegex(ValueError,'plano mudou'):module.apply(self.folder,self.private,'0'*64)
 def test_reject_changed_worker_before_remote(self):
  (self.folder/'src/worker.mjs').write_text('changed')
  with self.assertRaisesRegex(ValueError,'Artefato'):module.apply(self.folder,self.private,module.digest(self.folder/'plano.json'))
 def test_reject_credential_for_other_site(self):
  self.data['site_origin']='https://other.example';self.private.write_text(json.dumps(self.data))
  with self.assertRaisesRegex(ValueError,'destino difere'):module.apply(self.folder,self.private,module.digest(self.folder/'plano.json'))
 def test_reject_config_destination_despite_updated_hash(self):
  config=json.loads((self.folder/'wrangler.json').read_text());config['name']='outro-worker';(self.folder/'wrangler.json').write_text(json.dumps(config))
  plan=json.loads((self.folder/'plano.json').read_text());plan['files']['wrangler.json']=module.digest(self.folder/'wrangler.json');(self.folder/'plano.json').write_text(json.dumps(plan))
  with self.assertRaisesRegex(ValueError,'configuração de implantação'):module.apply(self.folder,self.private,module.digest(self.folder/'plano.json'))
 def test_private_file_permissions(self):
  self.private.chmod(0o644)
  with self.assertRaisesRegex(ValueError,'permissão 600'):module.credential(self.private)
 def test_receipt_preserves_partial_steps_and_resume_preserves_backup(self):
  stub=self.root/'wrangler_fake.py'
  stub.write_text("""import sys,os,json
from pathlib import Path
a=sys.argv[1:]
with Path(os.environ['INDE_TEST_COMMANDS']).open('a') as f:f.write(json.dumps(a)+'\\n')
if a[:2]==['d1','export']:Path(a[a.index('--output')+1]).write_text('-- synthetic backup only\\n')
if a[:2]==['deployments','list']:print(json.dumps([{'id':'old-deployment','versions':[{'version_id':'old-version','percentage':100}]}]))
if a[0]=='deploy' and os.environ.get('INDE_TEST_FAIL'):raise SystemExit(1)
sys.stdin.read() if a[:2]==['secret','bulk'] else None
""")
  commands=self.root/'commands.jsonl';sha=module.digest(self.folder/'plano.json')
  common={'INDE_TEST_COMMANDS':str(commands)}
  with patch.object(module,'wrangler_path',return_value=[sys.executable,str(stub)]),patch.object(module,'verify',return_value={'admin_access':True,'health':{'ready':True}}):
   with patch.dict(os.environ,{**common,'INDE_TEST_FAIL':'1'}):
    with self.assertRaisesRegex(ValueError,'Wrangler'):module.apply(self.folder,self.private,sha)
   receipt=json.loads((self.folder/'recibo.json').read_text());self.assertTrue(receipt['migrations_applied']);self.assertFalse(receipt['worker_deployed'])
   with patch.dict(os.environ,common),contextlib.redirect_stdout(io.StringIO()):module.apply(self.folder,self.private,sha)
  final=json.loads((self.folder/'recibo.json').read_text());self.assertTrue(final['worker_deployed']);self.assertTrue(final['admin_access'])
  calls=[json.loads(line) for line in commands.read_text().splitlines()];self.assertEqual(sum(c[:2]==['d1','export'] for c in calls),1)
  self.assertEqual(final['database_backup_sha256'],receipt['database_backup_sha256'])
  self.assertNotIn(self.data['admin_token'],commands.read_text())

if __name__=='__main__':unittest.main()
