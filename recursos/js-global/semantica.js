/* Tradução de marcações autorais para auxílios opcionais. Nenhuma atribuição é inferida. */
window.SemanticaLiterature={
 montar({obra,estrutura,raiz,area,destino}){
  const entidades=new Map();
  for(const p of obra.entidades||[])entidades.set(p.id,{nome:p.name,resumo:p.summary||'',tipo:p.type});
  for(const p of (obra.personagens||[]).filter(p=>Unilit.revelar(p,obra.id_obra,estrutura)))entidades.set(p.id,{nome:p.nome,resumo:p.descricao_curta||'',tipo:'character'});
  try{for(const p of JSON.parse(raiz.querySelector('script#story-entities[type="application/json"]')?.textContent||'[]'))if(p.id&&p.name&&!entidades.has(p.id))entidades.set(p.id,{nome:p.name,resumo:p.summary||'',tipo:p.type});}catch(_){}
  const tokens=value=>String(value||'').trim().split(/\s+/).filter(Boolean);
  const nomes=value=>tokens(value).map(id=>entidades.get(id)?.nome).filter(Boolean).join(', ');
  const labels={spoken:'falado',written:'escrito',telepathy:'telepatia',internal_monologue:'monólogo interior',free_indirect:'discurso indireto livre',stream_of_consciousness:'fluxo de consciência',question:'pergunta',statement:'afirmação',response:'resposta',reply:'réplica',initiative:'iniciativa',exposition:'exposição',action:'ação',summary:'resumo',transition:'transição',backstory:'passado',reflection:'reflexão',general:'geral',architecture:'arquitetura',appearance:'aparência',sensory:'sensorial',internal:'interna',external:'externa',omniscient:'onisciente',variable:'variável',first_person:'primeira pessoa',second_person:'segunda pessoa',third_person:'terceira pessoa',third_person_limited:'terceira pessoa limitada',third_person_omniscient:'terceira pessoa onisciente',objective:'objetiva',multiple:'múltipla'};
  const descrever=value=>tokens(value).map(v=>labels[v]||v.replaceAll('_',' ')).join(', ');
  const salva=Unilit.ler('unilit:v2:semantica',{}),configuracao=salva&&typeof salva==='object'?salva:{};
  const painel=document.createElement('details');painel.className='contexto-capitulo auxilios-opcoes';painel.dataset.semanticPanel='';
  const resumo=document.createElement('summary');resumo.textContent='Auxílios de leitura';painel.append(resumo);
  const status=document.createElement('p');status.className='contexto-pov';status.hidden=true;status.setAttribute('aria-live','polite');status.dataset.semanticPov='';raiz.before(status);
  const controles={},grupos={locutores:[],referencias:[],relacoes:[],modos:[]};
  for(const [chave,texto] of [['locutores','Identificar locutores e pensamentos'],['pov','Mostrar ponto de vista marcado'],['referencias','Consultar entidades mencionadas'],['relacoes','Navegar respostas e retomadas'],['modos','Distinguir narração e descrição']]){
   const label=document.createElement('label'),input=document.createElement('input');input.type='checkbox';input.dataset.semanticOption=chave;input.checked=configuracao[chave]===true;label.className='opcao';label.append(input,document.createTextNode(texto));painel.append(label);controles[chave]=input;
   input.onchange=()=>{const topo=area.getBoundingClientRect().top,ancora=[...raiz.querySelectorAll('p')].find(p=>p.getBoundingClientRect().bottom>topo),antes=ancora?.getBoundingClientRect().top;configuracao[chave]=input.checked;Unilit.salvar('unilit:v2:semantica',configuracao);aplicar();if(ancora)area.scrollTop+=ancora.getBoundingClientRect().top-antes;area.dispatchEvent(new Event('literature:auxilios'));};
  }
  const dialogo=document.createElement('dialog');dialogo.className='glossario-dialogo';dialogo.dataset.semanticEntity='';const titulo=document.createElement('h2'),descricao=document.createElement('p'),fechar=document.createElement('button');fechar.type='button';fechar.textContent='Fechar';titulo.id='semantica-entidade-titulo';dialogo.setAttribute('aria-labelledby',titulo.id);dialogo.append(titulo,descricao,fechar);destino.append(dialogo);let acionador;
  fechar.onclick=()=>dialogo.close();dialogo.addEventListener('close',()=>acionador?.focus({preventScroll:true}));
  const vistos=new Set(),primeiros=new Map();for(const el of raiz.querySelectorAll('[data-text-id]'))if(!primeiros.has(el.dataset.textId))primeiros.set(el.dataset.textId,el);
  const adicionar=(el,texto,grupo,acao)=>{const tag=document.createElement(acao?'button':'span');tag.className='etiqueta-locutor semantica-'+grupo;tag.dataset.semanticHint=grupo;tag.textContent=texto;if(acao){tag.type='button';tag.onclick=acao;}el.before(tag);grupos[grupo].push(tag);return tag;};
  for(const el of raiz.querySelectorAll('[data-locutor-id],[data-pensador-id],[data-speaker],[data-thinker],[data-target],[data-response-to],[data-reference],[data-callback],[data-narration-type],[data-description-aspect],[data-role="narration"],[data-role="description"]')){
   const key=el.dataset.textId;if(key&&vistos.has(key))continue;if(key)vistos.add(key);
   const pensamento=el.dataset.pensadorId||el.dataset.thinker,quem=el.dataset.displayName||nomes(pensamento||el.dataset.locutorId||el.dataset.speaker);
   if(quem){const extras=[];if(el.dataset.addressee&&nomes(el.dataset.addressee))extras.push('para '+nomes(el.dataset.addressee));for(const value of [el.dataset.medium,el.dataset.speechAct,el.dataset.interactionRole,el.dataset.thoughtForm,el.dataset.thoughtType])if(value)extras.push(descrever(value));adicionar(el,(pensamento?'Pensamento · ':'')+quem+(extras.length?' · '+extras.join(' · '):''),'locutores');}
   for(const id of tokens(el.dataset.target)){const entidade=entidades.get(id);if(!entidade)continue;let button;button=adicionar(el,'Consultar '+entidade.nome,'referencias',()=>{acionador=button;titulo.textContent=entidade.nome;descricao.textContent=entidade.resumo||'Sem descrição pública nesta edição.';dialogo.showModal();});button.setAttribute('aria-haspopup','dialog');}
   for(const [campo,nome] of [['responseTo','Resposta a'],['reference','Referência a'],['callback','Retomada de']])for(const target of tokens(el.dataset[campo])){const alvo=primeiros.get(target);if(!alvo)continue;adicionar(el,nome+' “'+alvo.textContent.trim().slice(0,72)+'”','relacoes',()=>{alvo.tabIndex=-1;alvo.scrollIntoView({block:'center',behavior:matchMedia('(prefers-reduced-motion: reduce)').matches?'instant':'smooth'});alvo.focus({preventScroll:true});});}
   if(el.dataset.role==='narration'||el.dataset.role==='description')adicionar(el,(el.dataset.role==='narration'?'Narração':'Descrição')+([el.dataset.narrationType,el.dataset.descriptionAspect].filter(Boolean).length?' · '+[el.dataset.narrationType,el.dataset.descriptionAspect].filter(Boolean).map(descrever).join(' · '):''),'modos');
  }
  const secoes=[...raiz.querySelectorAll('[data-pov-id],[data-pov-character],[data-pov-type]')];
  function nomePov(el){return el.dataset.povDisplayName||nomes(el.dataset.povId||el.dataset.povCharacter)||descrever(el.dataset.povType||el.dataset.povPerson);}
  function atualizar(){
   if(!controles.pov.checked||!secoes.length){status.hidden=true;return;}
   const box=(area===document.documentElement?{top:0}:area.getBoundingClientRect()),y=Math.min(innerHeight-1,box.top+Math.max(1,area.clientHeight)*.3),x=Math.max(1,Math.min(innerWidth-1,raiz.getBoundingClientRect().left+24));
   const candidatos=secoes.filter(s=>s.dataset.povScope==='interval').flatMap(s=>[...s.getClientRects()].filter(r=>r.top<=y&&r.bottom>y).map(r=>({s,distancia:x<r.left?r.left-x:x>r.right?x-r.right:0})));
   candidatos.sort((a,b)=>b.distancia-a.distancia);let el=candidatos.at(-1)?.s;const ativas=[];
   while(el&&raiz.contains(el)){if(el.matches('[data-pov-scope="interval"]'))ativas.push(el);el=el.parentElement;}
   const base=secoes.find(s=>s.dataset.povScope==='document')||secoes.find(s=>s.dataset.povScope!=='interval');
   const selecionada=ativas[0]||base;status.hidden=!selecionada;
   status.textContent=ativas.length>1?'Ponto de vista · declarações sobrepostas: '+[...new Set(ativas.map(nomePov))].join(' / '):selecionada?'Ponto de vista · '+nomePov(selecionada)+(selecionada.dataset.focalization?' · focalização '+descrever(selecionada.dataset.focalization):''):'';
  }
  for(const [key,items] of Object.entries(grupos))controles[key].disabled=!items.length;controles.pov.disabled=!secoes.length;
  function aplicar(){for(const [key,items] of Object.entries(grupos))for(const item of items)item.hidden=!controles[key].checked;atualizar();}
  const ouvir=()=>atualizar(),scrollSource=area===document.documentElement?window:area;area.addEventListener('literature:layout',ouvir);scrollSource.addEventListener('scroll',ouvir,{passive:true});
  if(Object.values(controles).every(c=>c.disabled)){const aviso=document.createElement('p');aviso.className='aviso-local';aviso.textContent='Este capítulo não possui marcações semânticas públicas. Os ajustes de conforto continuam disponíveis.';painel.append(aviso);}
  destino.append(painel);aplicar();return {painel,atualizar,desmontar(){scrollSource.removeEventListener('scroll',ouvir);area.removeEventListener('literature:layout',ouvir);status.remove();dialogo.remove();painel.remove();}};
 }
};
