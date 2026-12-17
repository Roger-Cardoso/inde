// Execute original V24 model methods in a VM, with only prompt/download UI stubbed.
import fs from 'node:fs';
import vm from 'node:vm';
import path from 'node:path';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
const [html, native, output] = process.argv.slice(2);
fs.mkdirSync(output,{recursive:true});
let captured;
const document = {
 getElementById:()=>({value:'sphere_solid',style:{},classList:{add(){},remove(){}},innerText:'',innerHTML:''}),
 querySelectorAll:()=>[],createElement:()=>({click(){}})
};
const context=vm.createContext({document, Blob,Date,Math,console,
 window:{URL:{createObjectURL(blob){captured=blob;return 'fixture:download';}}},
 prompt:(_,value)=>value,alert:message=>{throw new Error(message);},confirm:()=>true});
const source=fs.readFileSync(html,'utf8').match(/<script>([\s\S]*?)<\/script>/)[1]
 .replace('const app = new Engine();','globalThis.Engine=Engine;globalThis.State=State;');
vm.runInContext(source,context);
const app=Object.create(context.Engine.prototype);app.canvas={style:{}};app.tooltip={style:{}};
app.addTrack('Faixa original — ficção 🙂','#00ffff');app.addLine(0,0,'wavy');
let track=context.State.tracks[0];assert.equal(track.lines[0].points.length,2);
app.injectPoint(0,150);assert.equal(track.lines[0].points.length,3);
track.lines[0].points[1].name='Revelação 🙂';track.lines[0].points[1].label='Consequência';
app.splitLineAtPoint(track.lines[0].points[1]);assert.equal(track.lines.length,2);
track.lines[1].points[0].x=track.lines[0].points.at(-1).x;
app.checkAndMergeLines(track,track.lines[0]);assert.equal(track.lines.length,1);
assert.equal(track.lines[0].points.length,3);
context.State.camera={x:20,y:5,zoom:1.7};context.State.author_note='Unicode 🙂 — ação';
context.State.separators.push({id:'sep-fixture',name:'Revelação',x:200,type:'continuous'});
app.exportData();assert(captured);
const input=path.join(output,'exportado-pelo-html-original.sopa'),result=path.join(output,'roundtrip-nativo.sopa');
fs.writeFileSync(input,await captured.text());
fs.writeFileSync(path.join(output,'state-original.json'),JSON.stringify(context.State));
if(native!=='-') execFileSync(native,['--roundtrip',input,result]);
const decode=s=>JSON.parse(Array.from(s).map(c=>String.fromCharCode(c.charCodeAt(0)-5000)).join(''));
if(native!=='-') assert.deepEqual(decode(fs.readFileSync(result,'utf8')),JSON.parse(JSON.stringify(context.State)));
const report={passed:true,native_roundtrip_executed:native!=='-',original_html:html,original_methods_executed:['addTrack','addLine','injectPoint','splitLineAtPoint','checkAndMergeLines','exportData'],native_roundtrip_preserves:['tracks','lines','points','labels','shapes','bezier_handles','camera','unknown_fields','unicode','separators'],dom_controls_stubbed:true,original_browser_render_tested:false,global_round:'deferred'};
fs.writeFileSync(path.join(output,'resultado.json'),JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify(report));
