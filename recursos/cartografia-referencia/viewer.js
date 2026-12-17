'use strict';
(async function () {
  const info = {
    boundaries: ['Fronteiras internas', 'ADM1 e ADM2 variam entre países; as datas das fontes também variam. Clique próximo de um limite para consultar vizinhos e ano.'],
    biomes: ['Biomas e ecorregiões', 'RESOLVE Ecoregions 2017: 846 ecorregiões em 14 biomas e um registro não classificado; não é cobertura atual do solo.'],
    depths: ['Profundidades oceânicas', 'Isolinhas oceânicas generalizadas, a partir de 500 m; clique próximo de uma curva para consultar sua cota, sem interpolação do ponto.'],
    relief: ['Relevo terrestre', 'Curvas positivas a partir de 250 m; não há consulta de altitude arbitrária nem cálculo de percurso.'],
    hydro: ['Rios e lagos', 'Rede hidrográfica modelada; não informa todo córrego, água permanente ou navegabilidade.'],
    places: ['Localidades', 'Localidades GeoNames com carregamento regional; identidades externas e busca ainda não foram integradas.'],
    integrated: ['Composição de camadas', 'Escolha as camadas necessárias; cada complemento é carregado quando ativado. Fontes de datas e escalas diferentes podem divergir.']
  };
  const packages = {boundaries:'tiny-world-boundaries',biomes:'tiny-world-biomes',depths:'tiny-world-depths',
                    relief:'tiny-world-relief',hydro:'tiny-world-hydro',places:'tiny-world-expanded'};
  const q = new URLSearchParams(location.search), preset = q.get('p') || 'boundaries';
  if (!info[preset]) throw Error('Vista desconhecida.');
  const [name, description] = info[preset];
  document.getElementById('heading').textContent = 'Terra — '+name;
  document.getElementById('details').textContent = description;
  const status = document.getElementById('status');
  let failed=false,bridgeRevision=0,bridgeApplying=0;
  const post=value=>window.webkit?.messageHandlers?.indeMap?.postMessage(JSON.stringify(value));
  const asset = (pkg, path) => new URL('data/'+pkg+'/'+path, location.href).href;
  const scripts = new Map();
  function script(url) {
    if (scripts.has(url)) return scripts.get(url);
    const promise = new Promise((resolve, reject) => {
      const el = document.createElement('script'); el.src = url;
      el.onload = resolve; el.onerror = () => reject(Error('Não foi possível ler '+url.split('/').slice(-2).join('/')));
      document.head.appendChild(el);
    });
    scripts.set(url, promise); return promise;
  }
  function fail(error) {
    failed=true;post({event:'error',message:error.message||String(error)});
    status.dataset.state = 'error'; status.textContent = 'Referência incompleta; verifique a disponibilidade do pacote.';
    document.getElementById('error').textContent = error.message || String(error);
    document.title = 'Terra — '+name+' • erro';
  }
  window.addEventListener('error', event => fail(Error(event.message)));
  window.addEventListener('unhandledrejection', event => fail(event.reason || Error('Falha ao carregar os dados.')));
  try {
    const basePackage = preset === 'integrated' ? packages.places : packages[preset];
    const css = document.createElement('link'); css.rel='stylesheet';css.href=asset(basePackage,'vendor/leaflet.css');document.head.appendChild(css);
    await script(asset(basePackage, 'vendor/leaflet.js'));
    await script(asset(basePackage, (preset === 'places'||preset === 'integrated') ? 'dist/regional/tiny-world-regional.js' : 'vendor/tiny-world-all-10000.js'));
    const initial = preset === 'depths' ? [0,-30,4] : preset === 'boundaries' ? [-22,-44,7] : [-15,-52,5];
    const fragment = location.hash.slice(1).split(',').map(Number);
    const view = fragment.length===3 && fragment.every(Number.isFinite) && Math.abs(fragment[0])<=85 && Math.abs(fragment[1])<=180 && fragment[2]>=2 && fragment[2]<=19 ? fragment : initial;
    const map = L.map('map',{zoomControl:false,minZoom:2,maxZoom:19,fadeAnimation:false,zoomAnimation:false}).setView(view.slice(0,2),view[2]);
    const layers = new Map(); let baseReady=false, pending=0;
    const initializing = new Map(); let moduleQueue=Promise.resolve();
    function update() {
      if (failed) return;
      const active=[...layers.values()].filter(layer=>map.hasLayer(layer));
      const loading=!!(!baseReady || pending || bridgeApplying || active.some(layer=>layer.isLoading()));
      status.dataset.state=loading?'loading':'ready';
      const total=active.length+1;
      status.textContent=loading?'Lendo os arquivos locais necessários…':'Pronto • '+total+(total===1?' camada':' camadas')+' • zoom '+map.getZoom()+' • dados locais';
      document.title='Terra — '+name+(loading?' • carregando':' • pronto');
      if(window.indeMap) post(window.indeMap.snapshot(loading));
    }
    function track(layer) {
      layer.on('loading', update);layer.on('load',update);
      layer.on('tileerror',()=>{failed=true;fail(Error('Falha ao ler um bloco do mapa; os demais blocos não comprovam cobertura completa.'))});
      return layer;
    }
    const base = track(new L.GridLayer.TinyWorld({maxZoom:19,keepBuffer:1,render:preset==='boundaries'||preset==='integrated'?{state_borders:{options:{minZoom:99}}}:{}}));
    base.on('load',()=>{baseReady=true;update()});base.options.attribution='OpenStreetMap · Tiny World · GeoNames';base.addTo(map);
    function remember() {
      const c=map.getCenter();const lon=((c.lng+180)%360+360)%360-180;
      history.replaceState(null,'',location.pathname+location.search+'#'+[c.lat.toFixed(5),lon.toFixed(5),map.getZoom()].join(',')); update();
    }
    map.on('moveend',remember); remember();
    function go(lat,lon,z){map.setView([lat,lon],z,{animate:false})}
    document.getElementById('brazil').onclick=()=>go(-22,-44,7);
    document.getElementById('andes').onclick=()=>go(-15,-75,7);
    document.getElementById('atlantic').onclick=()=>go(0,-30,4);
    document.getElementById('world').onclick=()=>go(0,0,2);
    const specs={
      biomes:{file:'topo-layer.js',klass:'TinyBiomes',z:220,opacity:.35},
      relief:{file:'relief.js',klass:'TinyRelief',z:230,opacity:.5},
      depths:{file:'depths.js',klass:'TinyDepths',z:240,opacity:.65},
      hydro:{file:'hydro.js',klass:'TinyHydro',z:250,opacity:.75},
      boundaries:{file:'topo-layer.js',klass:'TinyBoundaries',z:260,opacity:.8}
    };
    async function enable(id, checked) {
      if (layers.has(id)) {
        checked?layers.get(id).addTo(map):map.removeLayer(layers.get(id));update();return;
      }
      if (!checked) return;
      if (initializing.has(id)) return initializing.get(id);
      pending++;update();
      const install=moduleQueue.then(async()=>{
        const spec=specs[id], pkg=packages[id];
        await script(asset(pkg,'dist/manifest.js'));await script(asset(pkg,spec.file));
        const pane=id+'Pane';map.createPane(pane);map.getPane(pane).style.zIndex=spec.z;map.getPane(pane).style.pointerEvents='none';
        const attribution={boundaries:'geoBoundaries gbOpen · licenças por fonte',biomes:'RESOLVE Ecoregions 2017 · CC BY 4.0',relief:'NOAA ETOPO 2022',depths:'NOAA ETOPO 2022',hydro:'HydroATLAS · HydroLAKES'}[id];
        const layer=track(new L.GridLayer[spec.klass]({pane,opacity:spec.opacity,attribution}));layers.set(id,layer);
        // A checkbox may have been cleared while its package was loading.
        const box=document.getElementById('layer-'+id);
        if (!box || box.checked) layer.addTo(map);
        if(id==='biomes') {
          document.getElementById('biome-label').hidden=false;
          const select=document.getElementById('biome');
          for(const biome of TinyBiomesManifest.biomes){const option=document.createElement('option');option.value=biome.id;option.textContent=biome.name;select.appendChild(option)}
          select.onchange=()=>{layer.options.biome=select.value;layer.redraw()};
        }
        if(id==='boundaries') {
          document.getElementById('adm-label').hidden=false;
          document.getElementById('adm2').onchange=e=>{layer.options.showADM2=e.target.checked;layer.redraw()};
        }
      });
      moduleQueue=install.catch(()=>{});
      const finished=install.finally(()=>{initializing.delete(id);pending--;update()});
      initializing.set(id,finished);return finished;
    }
    if(preset==='integrated') {
      for(const id of ['boundaries','biomes','relief','hydro','depths']) {
        const label=document.createElement('label'),box=document.createElement('input');box.type='checkbox';box.id='layer-'+id;
        box.onchange=()=>enable(id,box.checked).catch(error=>{failed=true;fail(error)});
        label.append(box,document.createTextNode(' '+info[id][0]));document.getElementById('layers').appendChild(label);
      }
    } else if(preset!=='places') await enable(preset,true);
    const placeBox=document.createElement('input');placeBox.type='checkbox';placeBox.id='layer-places';placeBox.checked=true;document.getElementById('layers').appendChild(placeBox);
    const order=['boundaries','biomes','depths','places','relief','hydro'];
    window.indeMap={
      fail,
      snapshot(loading=false){const c=map.getCenter();return {event:'state',revision:bridgeRevision,latitude:Math.max(-85,Math.min(85,c.lat)),longitude:((c.lng+180)%360+360)%360-180,zoom:map.getZoom(),layers:order.reduce((bits,id,i)=>bits|(document.getElementById('layer-'+id)?.checked?(1<<i):0),0),loading,mapCount:document.querySelectorAll('.leaflet-container').length,activeLayers:[...layers.keys()].filter(id=>map.hasLayer(layers.get(id)))}},
      async setState(state){
        if(!Number.isInteger(state.layers)||state.layers<0||state.layers>63||!Number.isSafeInteger(state.revision)||state.revision<bridgeRevision) return;
        if(![state.latitude,state.longitude,state.zoom].every(Number.isFinite)) throw Error('Enquadramento inválido.');
        bridgeRevision=state.revision;bridgeApplying++;
        try {
        for(const id of order)document.getElementById('layer-'+id).checked=!!(state.layers&(1<<order.indexOf(id)));
        for(const [id,layer] of layers)if(!document.getElementById('layer-'+id).checked)map.removeLayer(layer);
        base.options.render ||= {};base.options.render.city_labels={options:{minZoom:placeBox.checked?0:99}};base.redraw();
        map.setView([Math.max(-85,Math.min(85,state.latitude)),state.longitude],Math.max(2,Math.min(19,state.zoom)),{animate:false});
        const tasks=order.filter(id=>id!=='places').map(id=>enable(id,document.getElementById('layer-'+id).checked));
        await Promise.all(tasks);
        // Reconcile the final requested state after asynchronous installation.
        for(const [id,layer] of layers)document.getElementById('layer-'+id).checked?layer.addTo(map):map.removeLayer(layer);
        } finally {bridgeApplying--;update();}
      }
    };
    post({event:'ready'});
    update();
  } catch(error) {fail(error)}
})();
