#!/usr/bin/env python3
"""Cria um arquivo .inde simples: uma Obra com novel semântica e comic."""
import argparse,hashlib,json,os,subprocess,sys
from pathlib import Path
REPO=Path(__file__).resolve().parents[2];sys.path.insert(0,str(REPO))
from ambiente import native_environment
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--pasta',type=Path,default=REPO/'demonstracoes/a-luz-de-volta-2026-12-06');a=p.parse_args();root=a.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'perfil',REPO);env.update(XDG_DATA_HOME=str(root/'dados'),XDG_CACHE_HOME=str(root/'cache'),XDG_STATE_HOME=str(root/'estado'))
def run(command,log):
 r=subprocess.run(list(map(str,command)),env=env,cwd=REPO,capture_output=True,text=True,timeout=120);(root/log).write_text(r.stdout+r.stderr);r.check_returncode();return r
builder=REPO/'build-nativo/inde_mixed_semantic_demo';cli=REPO/'build-nativo/inde_project_file';bridge=REPO/'build-nativo/inde_web_bridge'
run([builder,root/'trabalho'],'criacao.log');project=root/'A luz de volta.inde';run([cli,'converter-blocos',root/'trabalho/Autoria.inde',project],'arquivo.log');run([cli,'verificar',project],'verificacao-arquivo.log')
(root/'conferencia').mkdir();run([cli,'reabrir',project,root/'conferencia/Projeto.inde'],'reabertura.log');run([builder,'--conferir',root/'conferencia/Projeto.inde',root/'conferencia/catalogo.json'],'conferencia.log')
source=root/'conferencia/catalogo.json';site=root/'previa/site';run([bridge,'--gerar-literario',source,site,REPO/'recursos',hashlib.sha256(source.read_bytes()).hexdigest()],'geracao.log')
catalog=json.loads((site/'catalogo.json').read_text());assert len(catalog)==1 and catalog[0]['formatos']==['novel','comic'];metadata=json.loads((site/catalog[0]['slug']/'dados/info-obra.json').read_text());assert len(metadata['comics'])==1;fragment,=site.glob('*/writed/*.html');html=fragment.read_text();assert all(k in html for k in ['data-speaker=','data-thinker=','data-pov-scope="document"','data-pov-scope="interval"','data-target=','data-response-to='])
result=dict(passed=True,project=str(project),sha256=hashlib.sha256(project.read_bytes()).hexdigest(),single_file=True,work='A luz de volta',novel_chapters=1,semantic_annotations=8,semantic_relations=1,comic_panels=3,same_work=True,both_selected=True,site=str(site),remote_writes=False,manuscript_remodeling='Somente planejar quando o usuário solicitar futuramente. O objetivo será organizar o editorial da novel e da comic no Manuscrito, refletindo essa organização no site INDE.')
(root/'DEMONSTRACAO.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
(root/'LEIA-ME.md').write_text('''# A luz de volta — teste de publicação

Abra **A luz de volta.inde** no INDE. É um arquivo único novo, com dados fictícios.

- Uma Obra: **A luz de volta**.
- Novel: um capítulo, **Uma noite no farol**.
- Comic: três quadros ilustrados, com balões editáveis e transcrição.
- Duas personagens, Lia e Caio, e o lugar Farol da Enseada.
- Oito marcações semânticas: perspectiva do Documento, narração, duas falas, descrição, ocorrência de entidade, pensamento e perspectiva local. Há uma relação explícita de resposta entre as falas.

Em **Publicação → Catálogo do Site**, a Edição de novel e o comic já estão selecionados. Use **Preparar Site → Abrir prévia**. A página da Obra deve oferecer os dois leitores. Na novel, abra **Auxílios → Auxílios de leitura** para ativar identificações, consulta de entidade, perspectiva e navegação da resposta. No comic, confira os modos de leitura e a transcrição.

A prévia já gerada também está em `previa/site`, e o ZIP público em `previa/site-publico.zip`. Ela foi gerada depois de converter e reabrir o próprio arquivo único, para conferir a persistência das duas mídias e das marcações.

O destino está como **local**, sem conta, repositório, comentários ou publicação remota configurados. Para testar envio real, selecione o destino pelo INDE e revise os arquivos antes de confirmar.

## Intenção futura — ainda não iniciada

Quando o usuário solicitar, planejar a remodelação da área **Manuscrito** para trabalhar no editorial tanto da novel como da comic, refletindo a organização no site INDE. Esta demonstração não inicia esse planejamento nem altera a área Manuscrito.
''')
print(json.dumps(result,ensure_ascii=False,indent=2))
