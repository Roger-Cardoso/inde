"""The distributed model must match its provenance and remain usable offline."""
import bz2,hashlib,json,re,subprocess,sys,tempfile,unittest
from pathlib import Path
BASE=Path(__file__).resolve().parents[2]
class ModelContract(unittest.TestCase):
 def test_distributed_model(self):
  root=BASE/'recursos/previsao';m=json.loads((root/'manifest.json').read_text());model=root/'pt-context-v1.lm'
  self.assertEqual(hashlib.sha256(model.read_bytes()).hexdigest(),m['model_sha256'])
  self.assertEqual(model.stat().st_size,m['model_bytes']);self.assertLess(model.stat().st_size,5_000_000)
  self.assertEqual(m['license'],'CC BY 2.0 FR');self.assertIn('Tatoeba',(root/'NOTICE.md').read_text())
  self.assertGreater(len((root/'CONTRIBUTORS.txt').read_text().splitlines()),100)
  order=0;counts={str(n):0 for n in range(1,6)}
  for line in model.read_text().splitlines():
   match=re.fullmatch(r'\\([1-5])-grams:',line)
   if match:order=int(match[1]);continue
   if not line or line.startswith(('#','\\')):continue
   count,*words=line.split();self.assertTrue(0<int(count)<1_000_000_000)
   self.assertEqual(len(words),order);counts[str(order)]+=1
  self.assertEqual(counts,m['ngrams']);self.assertLess(sum(counts.values()),300000)
 def test_punctuation_variants_are_deduplicated_before_split(self):
  with tempfile.TemporaryDirectory(prefix='inde-prediction-builder-') as folder:
   root=Path(folder);sentences=root/'sentences.bz2';credits=root/'credits.bz2'
   with bz2.open(sentences,'wt',encoding='utf-8') as f:f.write('1\tpor\tOlá, mundo!\n2\tpor\tOLÁ mundo.\n3\tpor\tEu li.\n')
   with bz2.open(credits,'wt',encoding='utf-8') as f:f.write('1\tpor\tOlá, mundo!\tContributor\n')
   subprocess.run([sys.executable,str(BASE/'scripts/manutencao/preparar-modelo-previsao.py'),'--sentences',str(sentences),'--credits',str(credits),'--output',str(root/'model'),'--evaluation',str(root/'eval')],check=True,stdout=subprocess.DEVNULL)
   m=json.loads((root/'model/manifest.json').read_text())
   self.assertEqual(m['unique_tokenized_segments'],2)
   self.assertEqual(m['train_segments']+m['heldout_segments'],2)
 def test_unicode_token_contract(self):
  import importlib.util
  path=BASE/'scripts/manutencao/preparar-modelo-previsao.py'
  spec=importlib.util.spec_from_file_location('prediction_builder',path);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
  self.assertEqual(list(module.segments('AÇA; guarda-chuva. d’água!')),[['aça'],['guarda-chuva'],['d’água']])
if __name__=='__main__':unittest.main()
