"""Measured native input and viewport continuity; synthetic documents only."""
import argparse,json,os,signal,sqlite3,statistics,subprocess,time
from pathlib import Path

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('root',type=Path)
parser.add_argument('--binary',type=Path)
parser.add_argument('--count',type=int,default=250)
parser.add_argument('--baseline',action='store_true')
parser.add_argument('--quick',action='store_true')
parser.add_argument('--existing-wm',action='store_true')
parser.add_argument('--fast-observer',action='store_true')
parser.add_argument('--navigation-checks',action='store_true')
parser.add_argument('--navigation-only',action='store_true')
parser.add_argument('--reopen',action='store_true')
args=parser.parse_args();BASE=Path(__file__).resolve().parents[2]
if args.navigation_only:args.quick=True;args.navigation_checks=True
root=args.root.resolve();root.mkdir(parents=True,exist_ok=False)
env=dict(os.environ,GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',INDE_EDITOR_PROFILE='1')
if args.fast_observer:env['INDE_PROBE_FAST']='1'
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
subprocess.run([str(BASE/'build-nativo/inde_editor_performance_fixture'),str(root/'fixture'),str(args.count)],env=env,check=True,capture_output=True)
binary=(args.binary or BASE/'build-nativo/inde-especial').resolve()
observer=root/'widgets.json';app=wm=log=None;records=[]
def state():
    try:return json.loads(observer.read_text())
    except (FileNotFoundError,json.JSONDecodeError):return {}
def x(*a):
    if args.existing_wm and a and a[0] in ['key','keydown','keyup','type','mousemove','mousedown','mouseup']:
        win=state().get('window')
        if win:subprocess.run(['xdotool','windowactivate','--sync',str(win)],env=env,check=True,capture_output=True,timeout=10)
    return subprocess.run(['xdotool',*map(str,a)],env=env,check=True,capture_output=True,timeout=10)
def wait(test,why,timeout=90):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why)
        s=state()
        if test(s):return s
        time.sleep(.025)
    raise RuntimeError(why)
def control(s,name=None,label=None):
    return next((c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))),None)
def click(name=None,label=None):
    s=wait(lambda s:control(s,name,label),'Controle '+str(name or label));c=control(s,name,label)
    x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def settle():
    last=None;tick=-1;stable=0
    def ready(s):
        nonlocal last,tick,stable
        if tick==s.get('observer_tick'):return False
        tick=s.get('observer_tick')
        v=tuple((c['name'],c.get('y'),c.get('height')) for c in s.get('controls',[]) if c['name'].startswith('writing-paragraph-') and c.get('hittable'))
        stable=stable+1 if v and v==last else 0;last=v
        return stable>=2 and not s.get('busy',False) and not s.get('viewport_pending',False)
    return wait(ready,'Layout estável')
def anchors(s):
    sheet=control(s,name='native-sheet-scroll')
    top=sheet['y'] if sheet else 280
    rows=[c for c in s.get('controls',[]) if c['name'].startswith('writing-paragraph-') and c.get('hittable') and c['y']>top+12]
    if not rows:raise RuntimeError('Sem parágrafo visível')
    return sorted(rows,key=lambda c:c['y'])[:3]
def anchor(s):return anchors(s)[0]
def record(name,action,preserve=True):
    before=settle();candidates=anchors(before);a=candidates[0]
    if name=='leitura-limpa-0' and not args.quick:subprocess.run(['import','-window',str(before['window']),str(root/'leitura-antes.png')],env=env,check=True,timeout=10)
    start=time.monotonic();action();after=settle()
    delta=None
    p=None
    for candidate in candidates:
        p=next((c for c in after.get('controls',[]) if c['name']==candidate['name']),None)
        if p:a=candidate;break
    if p:delta=p.get('origin_y',p['y'])-a.get('origin_y',a['y'])
    ok=not preserve or (delta is not None and abs(delta)<=2)
    records.append({'operation':name,'elapsed_ms':round((time.monotonic()-start)*1000,3),'anchor':a['name'],'screen_delta_y':delta,'preserved':ok,'required':preserve})
    if name=='leitura-limpa-0' and not args.quick:subprocess.run(['import','-window',str(after['window']),str(root/'leitura-depois.png')],env=env,check=True,timeout=10)
    (root/'medicoes.json').write_text(json.dumps(records,ensure_ascii=False,indent=2)+'\n')
    print('INDE-PERF',json.dumps(records[-1],ensure_ascii=False),flush=True)
def scroll_middle():
    c=control(state(),name='native-sheet-scroll');assert c
    x('mousemove','--window',state()['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click','--repeat',18,'--delay',20,5)
    settle()
try:
    if not args.existing_wm:
        with (root/'wm.log').open('w') as f:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=f,stderr=f)
    time.sleep(.6);log=(root/'app.log').open('w');start=time.monotonic()
    app=subprocess.Popen([str(binary),'--arquivo-usabilidade',str(root/'fixture/Projeto.inde'),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
    s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active'),'Abrir projeto')
    size=x('getdisplaygeometry').stdout.decode().split();width=min(1500,int(size[0])-40);height=min(1100,int(size[1])-80)
    x('windowactivate','--sync',s['window']);x('windowsize',s['window'],width,height)
    click(label='Manuscrito de performance');wait(lambda s:'objects' in s and len(s.get('objects',{}).get('paragraphs',[]))==args.count,'Abrir manuscrito');settle()
    if args.fast_observer:wait(lambda s:s.get('probe_fast') and s.get('probe_culled_units',0)>0,'Observador evita percorrer unidades fora da tela')
    opening=(time.monotonic()-start)*1000
    original_full=state()['content']
    # Leave the caret behind and scroll by actual wheel input. Presentation
    # changes must retain reading position rather than pull it to that caret.
    first=anchor(state());click(name=first['name']);scroll_middle()
    if not args.navigation_only:
        for i in range(4):record('leitura-limpa-'+str(i),lambda:click(name='editor-clean-reading'))
        for specialty in ['text','semantic','structure','composition']:
            record('especialidade-'+specialty,lambda specialty=specialty:click(name='specialty-'+specialty))
        for i in range(4):record('ferramentas-'+str(i),lambda:click(name='native-tools'))
    if not args.quick:
        click(name='specialty-text');settle()
        for name in ['editor-ribbon-toggle','editor-navigation-toggle']:
            for i in range(4):record(name+'-'+str(i),lambda name=name:click(name=name))
        for i in range(2):record('foco-'+str(i),lambda:click(label='Foco'))
        for dark in [True,False]:
            def theme(dark=dark):
                click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Comandos')
                x('type','--clearmodifiers','--delay',0,'Tema escuro' if dark else 'Tema claro');x('key','Return')
                wait(lambda s:s.get('theme_dark')==dark,'Tema')
            record('tema-'+str(dark),theme)
            for specialty in ['text','semantic','structure','composition']:
                record('tema-'+str(dark)+'-especialidade-'+specialty,lambda specialty=specialty:click(name='specialty-'+specialty))
        click(name='specialty-text');settle()
        for w in [max(900,width-220),width]:record('janela-'+str(w),lambda w=w:x('windowsize',state()['window'],w,height))
        for label in ['Espaçamento e recuos…','Réguas e guias…','Impressão…','Exportação HTML…']:
            def dialog(label=label):
                click(label=label);wait(lambda s:control(s,name='native-cancel') or control(s,label='Cancelar') or control(s,label='Fechar') or control(s,name='editor-output-close'),'Formulário '+label)
                if control(state(),name='editor-output-close'):click(name='editor-output-close')
                elif control(state(),name='native-cancel'):click(name='native-cancel')
                elif control(state(),label='Cancelar'):click(label='Cancelar')
                else:click(label='Fechar')
            record('formulario-'+label,dialog)
        for kind in ['table','formula','equation']:
            def cancel_insert(kind=kind):
                click(name='editor-insert');click(name='editor-insert-'+kind)
                wait(lambda s:control(s,name='native-cancel'),'Inserção '+kind);click(name='native-cancel')
            record('cancelar-insercao-'+kind,cancel_insert)
        # Presentational changes must not undo an intentional wheel gesture.
        click(name='editor-clean-reading');scroll_middle();s=settle();a=anchor(s)
        time.sleep(.6);s=settle();p=next(c for c in s['controls'] if c['name']==a['name'])
        assert abs(p['y']-a['y'])<=2,'Restauração disputou rolagem manual'
        records.append({'operation':'rolagem-manual-prevalece','elapsed_ms':0,'preserved':True,'required':False})
        click(name='editor-clean-reading');settle()
        # Focus a visible paragraph explicitly; typing must remain responsive
        # while preserving the rest of the manuscript and the canonical IDs.
        p=anchor(state());click(name=p['name']);x('key','End');settle()
        original=state()['content'];start=time.monotonic();x('type','--clearmodifiers','--delay',0,' abcdefghijklmnopqrstuvwxyz')
        wait(lambda s:len(s.get('content',''))==len(original)+27,'Digitação aceita');settle()
        records.append({'operation':'digitar-27','elapsed_ms':(time.monotonic()-start)*1000,'preserved':True,'required':False})
        start=time.monotonic();x('key','--repeat',27,'--delay',0,'BackSpace');wait(lambda s:s.get('content')==original,'Apagar 27 caracteres');settle()
        records.append({'operation':'apagar-27','elapsed_ms':(time.monotonic()-start)*1000,'preserved':True,'required':False})
        # Repeated empty-paragraph deletion must neither stall nor destroy a
        # section; undo must recover the same paragraph identities.
        for iteration in range(3):
            empty=None
            for attempt in range(12):
                s=state()
                empty=next((p for p in s['objects']['paragraphs'] if p['text']=='' and control(s,name='writing-paragraph-'+p['paragraph'])),None)
                if empty:break
                c=control(s,name='native-sheet-scroll');x('mousemove','--window',s['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click',5);settle()
            assert empty,'Nenhum vazio alcançável na fixture'
            click(name='writing-paragraph-'+empty['paragraph']);x('key','Home');before=state()['content'];before_ids=[p['paragraph'] for p in state()['objects']['paragraphs']]
            record('apagar-paragrafo-vazio-'+str(iteration),lambda:x('key','BackSpace'))
            wait(lambda s:len(s['objects']['paragraphs'])==len(before_ids)-1,'Vazio removido')
            record('desfazer-vazio-'+str(iteration),lambda:x('key','ctrl+z'))
            wait(lambda s:s.get('content')==before,'Vazio restaurado')
            assert [p['paragraph'] for p in state()['objects']['paragraphs']]==before_ids
        ids=[p['paragraph'] for p in state()['objects']['paragraphs']]
        record('formatar-negrito',lambda:x('key','Home','shift+End','ctrl+b'))
        record('desfazer-formatacao',lambda:x('key','ctrl+z'))
        assert state()['content']==original
        x('key','End')
        record('novo-paragrafo',lambda:x('key','Return'))
        wait(lambda s:len(s.get('objects',{}).get('paragraphs',[]))==len(ids)+1,'Enter cria parágrafo')
        record('desfazer-paragrafo',lambda:x('key','ctrl+z'))
        wait(lambda s:s.get('content')==original,'Desfazer Enter')
        assert [p['paragraph'] for p in state()['objects']['paragraphs']]==ids
        # Move the second visible paragraph: the reading anchor above it must
        # stay in place while the selected block changes order/hierarchy.
        candidates=anchors(state());click(name=candidates[min(1,len(candidates)-1)]['name'])
        record('reordenar-abaixo',lambda:x('key','alt+Down'))
        record('reordenar-acima',lambda:x('key','alt+Up'))
        for i in range(3):
            p=anchor(state());click(name=p['name']);x('key','Home','shift+End')
            def mark():
                x('key','ctrl+m');wait(lambda s:control(s,name='semantic-type'),'Tipos de trecho');click(label='Cancelar')
            record('cancelar-marcacao-'+str(i),mark)
    if not args.quick:
        def switch_documents():
            click(label='Notas de performance');wait(lambda s:s.get('content','').startswith('Notas de teste.'),'Outro documento')
            click(label='Manuscrito de performance');wait(lambda s:len(s.get('objects',{}).get('paragraphs',[]))==args.count,'Voltar ao manuscrito')
        record('trocar-documento-e-voltar',switch_documents)
    if args.navigation_checks:
        click(name='specialty-text');settle()
        record('abrir-busca-sem-salto',lambda:click(name='editor-find'))
        x('type','--clearmodifiers','--delay',0,'escritora')
        wait(lambda s:any('ocorrências' in label for label in s.get('labels',[])),'Busca incremental')
        settle()
        assert not any(c['name'].startswith('writing-paragraph-') for c in state().get('focus_path',[])), 'Busca incremental roubou foco do campo de pesquisa'
        target_index=3*args.count//4
        if target_index%13==7:target_index+=1
        x('key','ctrl+a');query=str(target_index)+'. A escritora';x('type','--clearmodifiers','--delay',0,query)
        wait(lambda s:any('1 de 1 ocorrências' in label for label in s.get('labels',[])),'Busca única')
        settle();target=next(p for p in state()['objects']['paragraphs'] if query in p['text'])
        row=next((c for c in state()['controls'] if c['name']=='writing-paragraph-'+target['paragraph'] and c.get('mapped')),None)
        sheet=control(state(),name='native-sheet-scroll');caret=row.get('caret') if row else None
        assert caret and sheet and caret['y']>=sheet['y'] and caret['y']+caret['height']<=sheet['y']+sheet['height'], 'Linha do resultado não foi revelada na folha nativa'
        assert any(c.get('role')=='entry' and c.get('value')==query and c.get('mapped') for c in state()['controls'])
        assert not any(c['name'].startswith('writing-paragraph-') for c in state().get('focus_path',[])), 'Resultado único roubou foco da busca'
        records.append({'operation':'busca-revela-destino-sem-roubar-foco','elapsed_ms':0,'preserved':True,'required':False})
        record('fechar-busca-sem-salto',lambda:click(label='Fechar busca'))
    assert state()['content']==original_full,'Apresentação ou edição reversível alterou a prosa'
    reading=anchors(state());expected_content=state()['content']
    if args.navigation_checks:(root/'reading-before-reopen.json').write_text(json.dumps({'anchors':reading,'sheet':control(state(),name='native-sheet-scroll')},indent=2)+'\n')
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');x('key','ctrl+q');assert app.wait(timeout=90)==0
    log.close()
    if not args.quick or args.navigation_only or args.reopen:
        observer.unlink(missing_ok=True);log=(root/'reopen.log').open('w')
        app=subprocess.Popen([str(binary),'--arquivo-usabilidade',str(root/'fixture/Projeto.inde'),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
        s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active'),'Reabrir projeto')
        x('windowactivate','--sync',s['window']);x('windowsize',s['window'],width,height)
        click(label='Manuscrito de performance');wait(lambda s:s.get('content')==expected_content,'Reabrir conteúdo salvo');s=settle()
        p=next((c for c in s['controls'] if c['name']==reading[0]['name']),None)
        if args.navigation_checks:(root/'reading-after-reopen.json').write_text(json.dumps({'anchor':p,'sheet':control(s,name='native-sheet-scroll')},indent=2)+'\n')
        delta=p.get('origin_y',p['y'])-reading[0].get('origin_y',reading[0]['y']) if p else None
        records.append({'operation':'salvar-encerrar-reabrir','elapsed_ms':0,'anchor':reading[0]['name'],'screen_delta_y':delta,'preserved':delta is not None and abs(delta)<=2,'required':True})
        x('key','ctrl+q');assert app.wait(timeout=90)==0;log.close()
        subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(root/'fixture/Projeto.inde'),str(root/'confirmed')],env=env,check=True,capture_output=True)
        with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
            assert db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall()
            assert db.execute("SELECT content FROM documents WHERE title='Manuscrito de performance'").fetchone()[0]==expected_content
        for logfile in ['app.log','reopen.log']:
            assert not any(k in (root/logfile).read_text() for k in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL','Segmentation fault'])

    failed=[v for v in records if not v['preserved']]
    result={'count':args.count,'opening_ms':opening,'operations':records,'failures':failed,'baseline':args.baseline,'display':env.get('DISPLAY'),'existing_wm':args.existing_wm,'fast_observer':args.fast_observer}
    (root/'resultado.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
    assert args.baseline or not failed,failed
except Exception:
    if app and app.poll() is None and 'window' in state():
        try:subprocess.run(['import','-window',str(state()['window']),str(root/'falha.png')],env=env,timeout=10)
        except subprocess.TimeoutExpired:pass
    raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=15)
    if log:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
