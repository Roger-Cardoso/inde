"""Native HTTP/auth/push integration against an explicit emulator and real Git objects."""
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
import unittest
from urllib.request import urlopen, Request

BASE=Path(__file__).resolve().parents[1]
BIN=Path(os.environ.get('INDE_GITHUB_TEST_BIN_DIR',BASE/'build-nativo'))
BRIDGE=BIN/'inde_web_bridge'
PROBE=BIN/'inde_github_probe'


class NativeGitHub(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='inde-github-')
        self.root=Path(self.temp.name)
        self.provider_log=(self.root/'provider.log').open('w')
        self.provider=subprocess.Popen(['python3',str(BASE/'servicos/github/tests/provider_fixture.py'),str(self.root/'provider-private')],
                                       stdout=self.provider_log,stderr=self.provider_log)
        config=self.root/'provider-private/provider.json'
        deadline=time.monotonic()+15
        while not config.exists():
            self.assertIsNone(self.provider.poll(),'Emulador GitHub encerrou')
            self.assertLess(time.monotonic(),deadline)
            time.sleep(.05)
        self.config=json.loads(config.read_text())
        self.env=dict(os.environ,XDG_CONFIG_HOME=str(self.root/'perfil'),HOME=str(self.root/'home'),
                      INDE_GITHUB_DEMO_CONFIG=str(config),INDE_PUBLICACAO_RECURSOS=str(BASE),PATH='/nonexistent')
        self.env.pop('DISPLAY',None);self.env.pop('WAYLAND_DISPLAY',None)
        self.env.pop('INDE_SERVICES_DEMO_CONFIG',None)

    def tearDown(self):
        self.provider.terminate()
        try:self.provider.wait(timeout=5)
        except subprocess.TimeoutExpired:self.provider.kill();self.provider.wait()
        self.provider_log.close();self.temp.cleanup()

    def control(self,**values):
        with urlopen(Request(self.config['control'],data=json.dumps(values).encode(),headers={'Content-Type':'application/json'}),timeout=10) as r:
            return json.load(r)

    def status(self):
        with urlopen(self.config['status'],timeout=10) as r:return json.load(r)

    def probe(self,phase='login-demo',accepted=True):
        result=subprocess.run([str(PROBE),phase,str(BASE),str(self.root/'account.json')],env=self.env,
                              capture_output=True,text=True,timeout=40)
        self.assertEqual(result.returncode==0,accepted,result.stdout+result.stderr)
        return result

    def generate(self,empty=False,mixed=False):
        source=self.root/('mixed-fixture' if mixed else 'fixture')
        if not source.exists():
            result=subprocess.run([str(BIN/('inde_site_publication_tests' if mixed else 'inde_object_publication_tests')),str(source)],env=self.env,
                                  capture_output=True,text=True,timeout=30)
            self.assertEqual(result.returncode,0,result.stderr)
        payload=json.loads((source/('misto.json' if mixed else 'catalogo-reaberto.json')).read_text())
        payload['site'].update(destination='github',repository='autoria/site',branch='main',
                               origin='https://autoria.github.io',base_path='/site')
        if empty:payload['editions']=[];payload['site']['catalog']=[]
        parent=self.root/('generation-empty' if empty else 'generation')
        parent.mkdir();snapshot=parent/'snapshot.json';snapshot.write_text(json.dumps(payload))
        tools=self.root/'tools'
        if not tools.exists():tools.mkdir();(tools/'zip').symlink_to('/usr/bin/zip')
        env=dict(self.env,PATH=str(tools))
        result=subprocess.run([str(BRIDGE),'--gerar-literario',str(snapshot),str(parent/'site'),str(BASE/'recursos'),
                               hashlib.sha256(snapshot.read_bytes()).hexdigest()],env=env,capture_output=True,text=True,timeout=30)
        self.assertEqual(result.returncode,0,result.stderr)
        return parent/'site'

    def pages(self,operation,site,approved='',accepted=True):
        result=subprocess.run([str(BRIDGE),'--pages',operation,str(site),'autoria/site','main',approved],
                              env=self.env,capture_output=True,text=True,timeout=60)
        self.assertEqual(result.returncode==0,accepted,result.stdout+result.stderr)
        return result.stdout if accepted else result.stderr

    def review(self,site):
        result=self.pages('revisar',site);digest=result.splitlines()[0]
        self.assertEqual(len(digest),64)
        return digest,json.loads((site.parent/'github-revisao.json').read_text())

    def test_authentication_refresh_pagination_and_local_disconnect(self):
        self.probe()
        account=json.loads((self.root/'account.json').read_text())
        self.assertEqual(account['login'],'autoria-ficticia');self.assertEqual(account['repositories_count'],3)
        before=self.status();self.probe('refresh-demo');after=self.status()
        self.assertEqual(after['refreshes'],before['refreshes']+1)
        self.assertTrue(any('page=2' in c['path'] for c in after['calls']) or
                        sum('/user/installations/42/repositories'==c['path'] for c in after['calls'])>=2)
        self.assertEqual(after['writes'],0)
        self.probe('disconnect');self.probe('account',accepted=False)
        self.assertEqual(self.status()['writes'],0)

    def test_authentication_denial_cancel_expiry_and_slow_down(self):
        for mode in ('disabled','denied','expired'):
            with self.subTest(mode=mode):
                self.control(device_mode=mode);self.probe(accepted=False)
        self.control(device_mode='normal');self.probe('cancel-demo',accepted=False)
        self.control(device_mode='slow');self.probe()
        self.assertTrue(any(interval>=5.9 for interval in self.status()['polls']))
        self.assertEqual(self.status()['writes'],0)

    def test_reviewed_push_and_deletions_preserve_unrelated_git_files(self):
        self.probe();site=self.generate();before=self.status()
        digest,review=self.review(site)
        self.assertEqual(before['heads'],self.status()['heads'])
        self.assertIn('.github/workflows/inde-pages.yml',review['mudancas'])
        self.assertTrue(all(path.startswith('publicado/') or path=='.github/workflows/inde-pages.yml' for path in review['mudancas']))
        self.pages('enviar',site,digest);after=self.status()
        self.assertNotEqual(before['heads']['autoria/site'],after['heads']['autoria/site'])
        self.assertEqual(before['outside_publication']['README.md'],after['outside_publication']['README.md'])
        self.assertEqual(before['outside_publication']['autoria/privado.txt'],after['outside_publication']['autoria/privado.txt'])
        self.assertIn('Site publicado',self.pages('consultar',site))
        _,same=self.review(site);self.assertFalse(same['mudancas'])
        empty=self.generate(empty=True);digest,review=self.review(empty)
        self.assertTrue(any(c['acao']=='remover' for c in review['mudancas'].values()))
        self.pages('enviar',empty,digest)
        final=self.status();self.assertEqual(after['outside_publication'],final['outside_publication'])

    def test_reviewed_mixed_site_with_comic_font_pushes_and_removes_as_one_package(self):
        self.probe();site=self.generate(mixed=True);before=self.status();digest,review=self.review(site)
        paths=review['mudancas'];self.assertTrue(any('/comic/' in p and p.endswith('/index.html') for p in paths))
        self.assertTrue(any(p.endswith('.ttf') for p in paths));self.assertTrue(any('/capitulo-1/' in p for p in paths))
        self.assertEqual(before['writes'],self.status()['writes']);self.pages('enviar',site,digest)
        after=self.status()
        for path,digest in before['outside_publication'].items():self.assertEqual(digest,after['outside_publication'][path])
        self.assertIn('.github/workflows/inde-pages.yml',after['outside_publication'])
        _,review=self.review(site);self.assertFalse(review['mudancas'])
        empty=self.generate(empty=True);digest,review=self.review(empty)
        self.assertTrue(any('/comic/' in p and c['acao']=='remover' for p,c in review['mudancas'].items()))
        self.pages('enviar',empty,digest);self.assertEqual(after['outside_publication'],self.status()['outside_publication'])

    def test_changed_branch_or_package_refuses_before_remote_writes(self):
        self.probe();site=self.generate();digest,_=self.review(site)
        self.control(advance=True);before=self.status()
        self.pages('enviar',site,digest,accepted=False)
        self.assertEqual(before['writes'],self.status()['writes'])
        self.assertEqual(before['heads'],self.status()['heads'])
        digest,_=self.review(site)
        review=site.parent/'github-revisao.json';review.write_text(review.read_text()+' ')
        self.pages('enviar',site,digest,accepted=False)
        digest,_=self.review(site)
        index=site/'index.html';index.write_text(index.read_text()+' adulteração')
        self.pages('enviar',site,digest,accepted=False)
        self.assertEqual(before['writes'],self.status()['writes'])

    def test_protected_branch_and_lost_ref_response_are_handled(self):
        self.probe();site=self.generate();digest,_=self.review(site);before=self.status()
        self.control(protected=True);self.pages('enviar',site,digest,accepted=False)
        self.assertEqual(before['heads'],self.status()['heads'])
        self.control(protected=False,lost_ref=True)
        digest,_=self.review(site);self.pages('enviar',site,digest)
        receipt=json.loads((site.parent/'github-recibo.json').read_text())
        self.assertEqual(receipt['commit'],self.status()['heads']['autoria/site'])

    def test_deleted_all_files_keeps_branch_and_accepts_reviewed_publication(self):
        self.probe();self.control(empty_current=True);site=self.generate();before=self.status()
        digest,review=self.review(site)
        self.assertTrue(review['arvore_vazia'])
        self.assertEqual(review['tree'],'4b825dc642cb6eb9a060e54bf8d69288fbee4904')
        self.assertEqual(review['head'],before['heads']['autoria/site'])
        self.assertEqual(before['writes'],self.status()['writes'])
        self.assertTrue(review['mudancas'])
        self.assertTrue(all(c['acao']=='criar' for c in review['mudancas'].values()))
        self.pages('enviar',site,digest);after=self.status()
        receipt=json.loads((site.parent/'github-recibo.json').read_text())
        self.assertEqual(receipt['commit'],after['heads']['autoria/site'])
        self.assertNotEqual(before['heads']['autoria/site'],after['heads']['autoria/site'])
        self.assertEqual(after['parents']['autoria/site'],[before['heads']['autoria/site']])
        tree_calls=[c for c in after['calls'] if c['method']=='POST' and c['path'].endswith('/git/trees')]
        self.assertFalse(tree_calls[0]['base_tree_present'])
        # A non-empty tree returning 404 must still refuse before any remote write.
        digest,_=self.review(site);self.control(missing_tree=True);writes=after['writes']
        self.pages('revisar',site,accepted=False)
        self.pages('enviar',site,digest,accepted=False)
        self.assertEqual(writes,self.status()['writes'])
        self.assertEqual(after['heads'],self.status()['heads'])

    def test_missing_pages_configuration_is_reported_without_admin_mutation(self):
        self.probe();site=self.generate();self.control(pages_ready=False)
        text=self.pages('revisar',site)
        self.assertIn('settings/pages',text)
        self.assertFalse(json.loads((site.parent/'github-revisao.json').read_text())['pages_ready'])
        self.assertFalse(any(c['method']!='GET' and c['path'].endswith('/pages') for c in self.status()['calls']))

    def test_deployment_states_explain_web_publication_and_failed_steps_without_writes(self):
        self.probe();site=self.generate();digest,_=self.review(site);self.pages('enviar',site,digest)
        before=self.status()
        for mode,expected in [('success','Site publicado'),('failure','Falha na implantação'),
                              ('cancelled','Implantação cancelada'),('timed_out','excedeu o prazo'),
                              ('queued','na fila'),('waiting','aguardando liberação'),
                              ('in_progress','em andamento'),('missing','ainda não registrou')]:
            with self.subTest(mode=mode):
                self.control(deployment_mode=mode);report=self.pages('consultar',site)
                self.assertIn(expected,report)
                if mode!='success':self.assertNotIn('Site publicado:',report)
                if mode in ('failure','cancelled','timed_out'):
                    self.assertIn('site anterior pode continuar',report)
                    self.assertIn('Run actions/deploy-pages@v4',report)
                    self.assertNotIn('Upload do pacote',report)
                    self.assertIn('/actions/runs/2',report)
        self.control(deployment_mode='details_unavailable');report=self.pages('consultar',site)
        self.assertIn('Falha na implantação',report);self.assertIn('não disponibilizou os detalhes',report)
        self.assertIn('/actions/runs/2',report)
        after=self.status();self.assertEqual(before['writes'],after['writes']);self.assertEqual(before['heads'],after['heads'])

    def test_generated_workflow_isolates_artifacts_across_retry_attempts(self):
        self.probe();site=self.generate();digest,_=self.review(site);self.pages('enviar',site,digest)
        repo=self.root/'provider-private/autoria-site.git'
        workflow=subprocess.run(['/usr/bin/git','--git-dir='+str(repo),'show','main:.github/workflows/inde-pages.yml'],
                                capture_output=True,text=True,check=True).stdout
        import re
        steps=workflow.split('\n      - ')
        upload=next(s for s in steps if 'upload-pages-artifact@' in s)
        deploy=next(s for s in steps if 'deploy-pages@' in s)
        name=re.search(r'^          name: (.+)$',upload,re.M).group(1)
        self.assertEqual(name,re.search(r'^          artifact_name: (.+)$',deploy,re.M).group(1))
        def evaluate(run,attempt):
            return name.replace('${{ github.run_id }}',str(run)).replace('${{ github.run_attempt }}',str(attempt))
        self.assertNotEqual(evaluate(1,1),evaluate(1,2));self.assertNotEqual(evaluate(1,1),evaluate(2,1))
        self.assertRegex(upload,r'(?m)^          path: publicado$')

    def test_consultation_follows_workflow_repair_only_when_full_public_tree_matches(self):
        self.probe();site=self.generate();digest,_=self.review(site);self.pages('enviar',site,digest)
        self.control(advance=True,deployment_mode='retry_recovered');before=self.status()
        report=self.pages('consultar',site)
        self.assertIn('nova execução do mesmo conteúdo',report);self.assertIn('Site publicado',report)
        self.assertEqual(before['writes'],self.status()['writes'])
        # A later catalog must not be mistaken for a deployment of the receipt.
        empty=self.generate(empty=True);digest,_=self.review(empty)
        receipt=(site.parent/'github-recibo.json').read_text()
        self.pages('enviar',empty,digest)
        (site.parent/'github-recibo.json').write_text(receipt)
        report=self.pages('consultar',site)
        self.assertIn('outro conteúdo',report);self.assertIn('Falha na implantação',report)
        self.assertNotIn('Site publicado:',report)


if __name__=='__main__':unittest.main()
