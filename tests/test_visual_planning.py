"""Focused model and single-file transport regression for planning routes/projection."""
import json,sqlite3,subprocess,tempfile,unittest
from pathlib import Path
REPO=Path(__file__).resolve().parents[1]
class VisualPlanning(unittest.TestCase):
 def test_reading_order_and_projection_survive_single_file_transport(self):
  with tempfile.TemporaryDirectory(prefix='inde-visual-transport-') as temporary:
   root=Path(temporary);fixture=root/'amostra'
   probe=subprocess.run([str(REPO/'build-nativo/inde_visual_planning_tests'),str(fixture)],capture_output=True,text=True,timeout=90)
   self.assertEqual(probe.returncode,0,probe.stdout+probe.stderr)
   data=json.loads((fixture/'fixture.json').read_text());source=Path(data['project'])
   cli=REPO/'build-nativo/inde_project_file'
   single=root/'Percursos.inde';reopened=root/'Reaberto.inde'
   for command in ([str(cli),'converter-blocos',str(source),str(single)], [str(cli),'reabrir',str(single),str(reopened)]):
    result=subprocess.run(command,capture_output=True,text=True,timeout=90)
    self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   def order(path):
    with sqlite3.connect('file:'+str(path/'data/project.sqlite3')+'?mode=ro',uri=True) as db:
     return db.execute('SELECT id,position FROM contextual_participations WHERE plan_id=? ORDER BY position,id',(data['children'],)).fetchall()
   self.assertEqual(order(source),order(reopened))
   attached=Path('data/cronoline')/(data['plan']+'.sopa')
   self.assertEqual((source/attached).read_bytes(),(reopened/attached).read_bytes())
   self.assertTrue(single.is_file())
if __name__=='__main__':unittest.main()
