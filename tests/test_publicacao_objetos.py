"""Publication through the real native Project/objects service and site generator."""
import base64
from copy import deepcopy
import hashlib
from html.parser import HTMLParser
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from zipfile import ZipFile

BASE = Path(__file__).resolve().parents[1]
BRIDGE = BASE / 'build-nativo/inde_web_bridge'
FIXTURE = BASE / 'build-nativo/inde_object_publication_tests'


class Document(HTMLParser):
    def __init__(self, html):
        super().__init__()
        self.elements = []
        self.text = []
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        self.elements.append((tag, dict(attrs)))

    def handle_data(self, text):
        self.text.append(text)


class ObjectPublication(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix='inde-publicacao-objetos-')
        cls.root = Path(cls.temp.name)
        cls.fixture = cls.root / 'ficção com espaços'
        cls.env = dict(os.environ, XDG_CONFIG_HOME=str(cls.root / 'config'),
                       INDE_PUBLICACAO_RECURSOS=str(BASE))
        cls.env.pop('DISPLAY', None)
        cls.env.pop('WAYLAND_DISPLAY', None)
        run = subprocess.run([str(FIXTURE), str(cls.fixture)], env=cls.env,
                             capture_output=True, text=True, timeout=60)
        if run.returncode:
            raise RuntimeError(run.stdout + run.stderr)
        cli = BASE / 'build-nativo/inde_project_file'
        for command in ([str(cli), 'converter-blocos', str(cls.fixture / 'Objetos.inde'), str(cls.root / 'Farol.inde')],
                        [str(cli), 'reabrir', str(cls.root / 'Farol.inde'), str(cls.root / 'transportado.inde')],
                        [str(FIXTURE), '--reabrir', str(cls.root / 'transportado.inde')]):
            result = subprocess.run(command, env=cls.env, capture_output=True, text=True, timeout=60)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
        cls.generated = {}
        for name in ('edicao', 'catalogo', 'catalogo-reaberto', 'catalogo-transportado'):
            source = (cls.root if name=='catalogo-transportado' else cls.fixture) / (name + '.json')
            target = cls.root / name / 'site'
            result = subprocess.run([str(BRIDGE), '--gerar-literario', str(source),
                                     str(target), str(BASE / 'recursos'),
                                     hashlib.sha256(source.read_bytes()).hexdigest()],
                                    env=cls.env, capture_output=True, text=True, timeout=60)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)
            cls.generated[name] = target

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_edition_catalog_and_reopened_project_keep_objects_and_private_boundaries(self):
        for name, target in self.generated.items():
            with self.subTest(name=name):
                chapter, = target.glob('*/writed/*.html')
                html = chapter.read_text()
                document = Document(html)
                tags = [tag for tag, _ in document.elements]
                self.assertIn('table', tags)
                self.assertEqual(tags.count('th'), 2)
                self.assertEqual(tags.count('td'), 2)
                self.assertEqual(tags.count('img'), 2)
                self.assertIn('strong', tags)
                self.assertIn('Distância: 42 milhas.', ''.join(document.text))
                self.assertIn('7', document.text)
                self.assertIn('Fecho selecionável.', ''.join(document.text))
                self.assertIn('Rota &amp; &lt;destino&gt;', html)
                self.assertIn('Valor &lt;seguro&gt;', html)
                self.assertTrue(any(a.get('data-role') == 'dialogue' and a.get('data-speaker')
                                    for _, a in document.elements))
                for path in target.rglob('*'):
                    if path.suffix in ('.html', '.json', '.css', '.js'):
                        self.assertNotIn('SEGREDO-', path.read_text(), str(path))
                self.assertNotIn('declara trecho', html)

    def test_reading_order_is_dom_order_and_visual_pairs_have_independent_geometry(self):
        data = json.loads((self.fixture / 'edicao.json').read_text())
        objects = data['snapshot']['units'][0]['documents'][0]['objects']
        self.assertNotEqual(objects['author_order'], objects['visual_order'])
        chapter, = self.generated['edicao'].glob('*/writed/*.html')
        document = Document(chapter.read_text())
        nodes = {a['data-object-id']: a for _, a in document.elements if 'data-object-id' in a}
        self.assertEqual(list(nodes), objects['author_order'])
        pair, = objects['rows']
        left, right = (nodes[k]['style'] for k in pair['children'])
        self.assertIn('grid-column:1 / span 350', left)
        self.assertIn('grid-column:351 / span 650', right)
        self.assertIn('padding-inline-end:12.000000px', left)

    def test_images_and_equations_are_self_contained_pngs_and_offline_keeps_composition(self):
        chapter, = self.generated['catalogo'].glob('*/writed/*.html')
        images = [a for tag, a in Document(chapter.read_text()).elements if tag == 'img']
        for image in images:
            self.assertTrue(image['src'].startswith('data:image/png;base64,'))
            content = base64.b64decode(image['src'].split(',', 1)[1], validate=True)
            self.assertEqual(content[:8], b'\x89PNG\r\n\x1a\n')
            self.assertTrue(image['alt'])
        self.assertTrue(any('\\frac' in image['alt'] for image in images))
        offline, = self.generated['catalogo'].glob('*/offline.html')
        html = offline.read_text()
        self.assertIn('inde-composition', html)
        self.assertIn('@media(max-width:700px)', html)
        self.assertEqual(sum(tag == 'img' for tag, _ in Document(html).elements), 2)
        standalone, = self.generated['catalogo'].glob('*/leitor-autocontido.html')
        self.assertIn('inde-composition', standalone.read_text())

    def test_legacy_python_entry_point_uses_native_composite_renderer(self):
        import publicacao
        target = self.root / 'python-entry' / 'site'
        result = publicacao.build_native_edition(self.fixture / 'edicao.json', target)
        self.assertEqual(Path(result['site']), target)
        chapter, = target.glob('*/writed/*.html')
        self.assertIn('data-object-kind="equation"', chapter.read_text())

    def test_text_only_adapter_refuses_to_drop_object_payload(self):
        import ponte_inde
        snapshot = json.loads((self.fixture / 'edicao.json').read_text())['snapshot']
        with self.assertRaisesRegex(ValueError, 'publicador nativo'):
            ponte_inde.project_work(snapshot)

    def test_invalid_object_payloads_refuse_before_creating_public_output(self):
        original = json.loads((self.fixture / 'edicao.json').read_text())
        for name in ('image_hash', 'unsafe_style', 'unsafe_equation', 'duplicate_order', 'text_range'):
            with self.subTest(name=name):
                data = deepcopy(original)
                objects = data['snapshot']['units'][0]['documents'][0]['objects']
                if name == 'image_hash':
                    next(b for b in objects['blocks'] if b['kind']=='image')['sha256']='0'*64
                elif name == 'unsafe_style':
                    next(b for b in objects['blocks'] if b['kind']=='table')['appearance']['text_color']='red;position:fixed'
                elif name == 'unsafe_equation':
                    next(b for b in objects['blocks'] if b['kind']=='equation')['source']=r'\input{/etc/passwd}'
                elif name == 'duplicate_order':
                    objects['author_order'][0]=objects['author_order'][1]
                else:
                    next(b for b in objects['blocks'] if b['kind']=='text')['end']=1000000
                parent=self.root/('refused-'+name)
                parent.mkdir();sentinel=parent/'preservar.txt';sentinel.write_text('Preservar saída anterior')
                source=parent/'entrada.json';source.write_text(json.dumps(data))
                target=parent/'site'
                result=subprocess.run([str(BRIDGE),'--gerar-literario',str(source),str(target),
                                       str(BASE/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],
                                      env=self.env,capture_output=True,text=True,timeout=30)
                self.assertNotEqual(result.returncode,0)
                self.assertFalse(target.exists())
                self.assertFalse((parent/'site-publico.zip').exists())
                self.assertEqual(sentinel.read_text(),'Preservar saída anterior')

    def test_public_zip_contains_verified_outputs_without_source_or_retired_items(self):
        for target in self.generated.values():
            with ZipFile(target.parent/'site-publico.zip') as archive:
                names=archive.namelist()
                self.assertFalse(any(n.endswith(('.sqlite3','.inde')) or 'retrato' in n for n in names))
                for name in names:
                    self.assertNotIn(b'SEGREDO-',archive.read(name),name)
            manifest=json.loads((target/'inde-publicacao.json').read_text())
            for name,digest in manifest['arquivos'].items():
                self.assertEqual(hashlib.sha256((target/name).read_bytes()).hexdigest(),digest)


if __name__ == '__main__':
    unittest.main()
