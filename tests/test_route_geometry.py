"""Persistent per-child face coordinates survive native .inde transport."""
import json,sqlite3,subprocess,tempfile,unittest
from pathlib import Path
REPO=Path(__file__).resolve().parents[1]
class RouteGeometry(unittest.TestCase):
 def test_face_positions_survive_single_file_transport(self):
  with tempfile.TemporaryDirectory(prefix='inde-face-transport-') as temp:
   root=Path(temp);fixture=root/'ficção de marcos'
   result=subprocess.run([str(REPO/'build-nativo/inde_route_geometry_tests'),str(fixture)],capture_output=True,text=True,timeout=120)
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   data=json.loads((fixture/'fixture.json').read_text());source=Path(data['project'])
   cli=REPO/'build-nativo/inde_project_file';single=root/'Marcos editados.inde';reopened=root/'Projeto reaberto.inde'
   for command in ([str(cli),'converter-blocos',str(source),str(single)],[str(cli),'reabrir',str(single),str(reopened)]):
    result=subprocess.run(command,capture_output=True,text=True,timeout=120)
    self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   def positions(project):
    with sqlite3.connect('file:'+str(project/'data/project.sqlite3')+'?mode=ro',uri=True) as db:
     self.assertEqual(db.execute('PRAGMA foreign_key_check').fetchall(),[])
     return db.execute('SELECT visual_id,child_id,x,y FROM contextual_visual_points ORDER BY visual_id,child_id').fetchall()
   self.assertEqual(positions(source),positions(reopened));self.assertGreater(len(positions(reopened)),0)
if __name__=='__main__':unittest.main()
