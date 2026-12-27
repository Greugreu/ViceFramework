// SPDX-License-Identifier: MPL-2.0
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const exec = require('node:child_process').execFileSync;
const studio = path.join(__dirname,'..','studio');
const scripts = fs.readFileSync(path.join(studio,'index.html'),'utf8');
for (const [,file] of scripts.matchAll(/<script defer src="([^"]+)"/g))
  exec(process.execPath,['--check',path.join(studio,file)]);
require('../studio/format.js');
require('../studio/racks.js');
const api = globalThis.VicePack;
const layerSchema=require('../schema/wardrobe.v1.schema.json').$defs.item.properties.layer;
assert.deepEqual(layerSchema.enum,Object.keys(api.layers));
assert.equal(layerSchema.default,'auto');
const root = path.join(__dirname,'..','examples');
const cli = process.argv[2];
const examples = fs.readdirSync(root).filter(n=>n.startsWith('example.'));
assert.equal(api.id('sample.dunes','cape'),'B91A826D');
assert.ok(examples.includes('example.original'));
for(const name of examples) {
  const raw = fs.readFileSync(path.join(root,name,'wardrobe.json'),'utf8');
  const p = api.read(raw);
  assert.deepEqual(p,JSON.parse(raw));
  for (const x of p.items){
    const id=exec(cli,['id',p.namespace,x.id],{encoding:'utf8'}).trim();
    assert.equal(api.id(p.namespace,x.id),id);
  }
  if(name==='example.tailor')assert.equal(api.files(p).length,13);
  if(name==='example.original'){
    const [item]=p.items;
    assert.equal(p.items.length,1);
    assert.deepEqual(item.source,{type:'model',fits:{all:'flight'}});
    assert.equal(api.id(p.namespace,item.id),'35F24BF1');
    assert.equal(api.files(p).length,4);
    assert.ok(globalThis.ViceRacks.some(([actor,,,supplier,rack,anchor])=>
      actor===item.actor && item.template===anchor && supplier===item.shop.supplier &&
      rack===item.shop.rack && anchor===item.shop.anchor));
  }
}
for (const [actor,shop,category,supplier,rack,anchor] of globalThis.ViceRacks){
  const p=api.create(),x=p.items[0];
  assert.ok(shop && category);
  x.actor=actor;x.template=anchor;x.shop={supplier,rack,anchor};
  assert.deepEqual(api.validate(p),[]);
}
// An outfit is a temporary projection of this actor's garments. Every
// order of selection and removal must work without changing the source.
const outfit=api.read(fs.readFileSync(path.join(root,'example.layers','wardrobe.json'),'utf8'));
const originalOutfit=api.serialize(outfit);
const [swimTop,wrap,swimBottom,shorts]=outfit.items;
const coverageSchema=require('../schema/wardrobe.v1.schema.json').$defs.item.properties.coverage;
assert.deepEqual(coverageSchema.enum,['template','preserve_torso']);
assert.equal(coverageSchema.default,'template');
assert.deepEqual(api.coverageIds('sample.dunes',{id:'cape'}),['26EB0EFA','E8CE388E']);
const sheer=api.read(originalOutfit);
const cove=sheer.items[1];
assert.ok(api.coverageAllowed(cove));
cove.coverage='template';
assert.deepEqual(api.read(api.serialize(sheer)),outfit);
for(const value of [false,null,1,{},[],'','TEMPLATE','none']){
  cove.coverage=value;
  assert.throws(()=>api.read(api.serialize(sheer)),/torso coverage/);
}
cove.coverage='preserve_torso';
assert.deepEqual(api.read(api.serialize(sheer)),sheer);
assert.equal(api.productId(sheer.namespace,cove),api.productId(outfit.namespace,wrap));
const duplicate=api.duplicate(sheer,1);
assert.equal(sheer.items[duplicate].coverage,cove.coverage);
assert.deepEqual(api.validate(sheer),[]);
for(const dep of api.coverageIds(sheer.namespace,cove)){
  assert.ok(!api.coverageIds(sheer.namespace,sheer.items[duplicate]).includes(dep));
  cove.source.material=dep;
  assert.throws(()=>api.read(api.serialize(sheer)),/overlaps/);
  delete cove.source.material;
  sheer.items[duplicate].source={type:'provider',module:'atelier',kit:dep};
  delete sheer.items[duplicate].coverage;
  assert.throws(()=>api.read(api.serialize(sheer)),/distinct product/);
  sheer.items[duplicate].source=wrap.source;
  sheer.items[duplicate].coverage='preserve_torso';
}
sheer.items.pop();
for(const source of [
  {type:'provider',module:'atelier',kit:'33333333'},
  {type:'kit',kit:'33333333'},
  {type:'modmee',entry:'example',appearance:'plain'},
]){
  cove.source=source;
  assert.ok(!api.coverageAllowed(cove));
  assert.throws(()=>api.read(api.serialize(sheer)),/Preserve torso/);
}
cove.source={type:'restyle',kit:'33333333'};
assert.deepEqual(api.validate(sheer),[]);
for(const [actor,,,supplier,rack,anchor,layer] of globalThis.ViceRacks){
  const upper=['top','outerwear','one_piece'].includes(layer);
  const x={...cove,actor,template:anchor,shop:{supplier,rack,anchor},layer};
  for(let n=0;n<2;++n){
    assert.equal(api.coverageAllowed(x),upper);
    assert.equal(!api.validate({...sheer,items:[x]}).length,upper);
    delete x.layer;
  }
}
function orders(rows){
  if(!rows.length)return [[]];
  return rows.flatMap(x=>orders(rows.filter(y=>y!==x)).map(rest=>[x,...rest]));
}
const combinations=orders(outfit.items);
for(const sequence of combinations){
  const dressed=sequence.reduce(api.tryLayer,[]);
  assert.deepEqual(dressed,sequence);
  for(const order of combinations){
    let picks=dressed;
    for(const row of order){
      const rest=picks.filter(x=>x!==row);
      picks=api.tryLayer(picks,row);
      assert.deepEqual(picks,rest);
    }
    assert.equal(picks.length,0);
  }
}
const dress={...wrap,layer:'one_piece',template:'07E3474A',shop:{anchor:'07E3474A'}};
const jacket={...wrap,layer:'outerwear',template:'26ACDD66',shop:{anchor:'26ACDD66'}};
const other={...swimTop,finish:'Mint'};
const otherActor={...shorts,actor:'jason',template:'0B740801',shop:{anchor:'0B740801'}};
const clothed=[...outfit.items,jacket,otherActor];
const set=api.tryLayer(clothed,dress);
assert.deepEqual(set,[swimTop,swimBottom,jacket,otherActor,dress]);
assert.deepEqual(api.tryLayer(set,shorts),[swimTop,swimBottom,jacket,otherActor,shorts]);
assert.deepEqual(api.tryLayer(set,wrap),[swimTop,swimBottom,jacket,otherActor,wrap]);
assert.deepEqual(api.tryLayer(set,other),[swimBottom,jacket,otherActor,dress,other]);
assert.deepEqual(api.tryLayer(set,{...other,layer:'top'}),set);
assert.deepEqual(api.tryLayer(set,{template:'99124422',shop:{anchor:'99124422'}}),set);
const hat={...wrap,layer:'accessory',template:'258122D1',shop:{anchor:'258122D1'}};
const shoe={...hat,template:'2837B2DA',shop:{anchor:'2837B2DA'}};
const heel={...shoe,template:'2837b2da'};
assert.deepEqual(api.tryLayer([hat,shoe],heel),[hat,heel]);
const boots={...hat,template:'161FE7D1',shop:{anchor:'161FE7D1'}};
const sandals={...hat,template:'01732501',shop:{anchor:'01732501'}};
const customBoots={...boots,template:'AE007EFE'};
for(const pair of [boots,sandals,customBoots]){
  const worn=api.tryLayer([hat,shoe,swimTop,shorts],pair);
  assert.deepEqual(worn,[hat,swimTop,shorts,pair]);
  assert.deepEqual(api.tryLayer(worn,pair),[hat,swimTop,shorts]);
  assert.deepEqual(api.tryLayer(worn,hat),[swimTop,shorts,pair]);
}
assert.equal(api.serialize(outfit),originalOutfit);
const layerPack=api.create(), sample=layerPack.items[0];
assert.equal(api.placement(sample).actual,'bottom');
assert.equal(Object.hasOwn(sample,'layer'),false);
for(const [id,layer] of Object.entries(globalThis.ViceLayerAliases)){
  const copy=api.create(), row=copy.items[0];
  row.template=id.toLowerCase(); row.shop.anchor=id;
  assert.equal(api.placement(row).actual,layer);
  row.layer=layer==='accessory'?'top':'accessory';
  assert.ok(api.placement(row).error);
}
// Known mesh and training templates can share the same exclusive slot.
// Shared exclusion groups are fit-dependent, so keep both picks to inspect.
assert.equal(Object.keys(globalThis.ViceLayerAliases).length,82);
const fitSample = id => ({actor:'lucia',template:id.toLowerCase(),shop:{anchor:id}});
const issues={slot:0,group:0};
for(const rule of globalThis.ViceFitRules){
  for(const a of rule.outerIds)for(const b of rule.innerIds){
    const outside=fitSample(a), inside=fitSample(b);
    assert.equal(api.placement(outside).actual,rule.outer);
    assert.equal(api.placement(inside).actual,rule.inner);
    for(const [x,y] of [[outside,inside],[inside,outside]]){
      assert.equal(api.fitIssue(x,y),rule.reason);
      const kept=rule.reason==='slot'?[jacket,y]:[jacket,x,y];
      assert.deepEqual(api.tryLayer([jacket,x],y),kept);
      assert.deepEqual(api.tryLayer(kept,y),kept.slice(0,-1));
      assert.equal(api.fitIssue({...x,actor:'jason'},y),undefined);
      assert.equal(api.fitIssue({...x,template:'AE007EFE'},y),undefined);
    }
    issues[rule.reason]++;
  }
}
assert.deepEqual(issues,{slot:224,group:31});
// These bustier finishes share one standard group, separate from the
// other tops and inner tops. Check membership independently of the table.
const bustier=fitSample('7B0E2420');
const finishes=['02DAD88B','5A98B754','6D3B06AC'];
for (const [id,role] of Object.entries(globalThis.ViceLayerAliases)) {
  if (role!=='under_top') continue;
  const inner=fitSample(id), expected=finishes.includes(id)?'group':undefined;
  assert.equal(api.fitIssue(bustier,inner),expected);
  assert.equal(api.fitIssue(inner,bustier),expected);
}
for (const id of finishes) {
  const inner=fitSample(id);
  assert.equal(api.placement(inner).actual,'under_top');
  assert.equal(api.fitIssue(fitSample('1DDBB195'),inner),undefined);
  assert.deepEqual(api.tryLayer([bustier],inner),[bustier,inner]);
  assert.deepEqual(api.tryLayer([inner],bustier),[inner,bustier]);
}
assert.deepEqual(api.tryLayer([fitSample('0FC8E536')],swimTop),[fitSample('0FC8E536'),swimTop]);
// Compare every typed shortcut against the exported native reader. Use
// one reference item at a time so no game models or other packs are needed.
const temp=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'vf-roles-'));
const testPack=path.join(temp,'example.resident');
const manifest=path.join(testPack,'wardrobe.json');
fs.mkdirSync(testPack);
try {
  const fixture=JSON.parse(fs.readFileSync(path.join(root,'example.resident','wardrobe.json'),'utf8'));
  const [row]=fixture.items;
  for(const [id,layer] of Object.entries(globalThis.ViceLayerAliases)){
    row.template=row.shop.anchor=id;
    fs.writeFileSync(manifest, JSON.stringify(fixture));
    const native=exec(cli,['inspect',testPack],{encoding:'utf8'});
    assert.ok(native.includes('/ layer '+layer+'\n')||native.includes('/ layer '+layer+'\r\n'),id+' '+native);
    assert.equal(api.placement(row).actual,layer);
  }
} finally {
  if(fs.existsSync(manifest))fs.unlinkSync(manifest);
  fs.rmdirSync(testPack);
  fs.rmdirSync(temp);
}
for (const layer of Object.keys(api.layers).filter(k=>k!=='auto'))
  assert.ok(globalThis.ViceRacks.some(r=>r[0]==='lucia' && r[6]===layer));
for (const [actor,,,supplier,rack,anchor,layer] of globalThis.ViceRacks){
  const copy=api.create(),row=copy.items[0];
  Object.assign(row,{actor,template:anchor,shop:{supplier,rack,anchor}});
  assert.equal(api.placement(row).actual,layer);
  const old=api.productId(copy.namespace,row);
  for(const key of Object.keys(api.layers)){
    row.layer=key;
    assert.equal(api.validate(copy).length===0,key==='auto'||key===layer);
    assert.equal(api.productId(copy.namespace,row),old);
  }
  row.layer=layer;
  const n=api.duplicate(copy,0);
  assert.equal(copy.items[n].layer,layer);
  assert.equal(api.read(JSON.stringify(copy)).items[0].layer,layer);
}
for(const bad of ['','upper','__proto__',null,false,[],{},7,'constructor','under_top ']){
  sample.layer=bad;
  assert.ok(api.validate(layerPack).length);
  assert.throws(()=>api.read(JSON.stringify(layerPack)));
}
sample.layer='auto';
const canonical=api.read(JSON.stringify(layerPack));
assert.equal(Object.hasOwn(canonical.items[0],'layer'),false);
for(const shop of [null,{},[],false,undefined]){
  const broken=api.create();
  broken.items[0].shop=shop;
  assert.ok(api.validate(broken).length);
  assert.throws(()=>api.read(JSON.stringify(broken)),/shop fields/);
}
sample.layer='under_bottom';
assert.equal(api.placement(sample).suggestion[5],'6C1C0671');
assert.equal(sample.template,'DF709AA2');
const pack=api.create();
assert.deepEqual(api.validate(pack),[]);
assert.deepEqual(api.files(pack),['wardrobe.json', 'models/vf_atelier_tidal_wrap.zdd',
  'models/vf_atelier_tidal_wrap+hi.zdd','models/vf_atelier_tidal_wrap+lo.zdd']);
api.duplicate(pack,0);
assert.deepEqual(api.validate(pack),[]);
assert.equal(api.files(pack).length,4);
pack.items[1].source.material='51D612F9';
assert.deepEqual(api.validate(pack),[]);
assert.equal(api.files(pack).length,4);
for(const value of [false,null,pack.items[1].template,'BAD','00000000',api.id(pack.namespace,'wrap')]){
  pack.items[1].source.material=value;
  assert.ok(api.validate(pack).length);
}
delete pack.items[1].source.material;
pack.items[1].id='wrap';
assert.ok(api.validate(pack).length);
assert.throws(()=>api.read('{"version":1,"\\u0076ersion":1}'),/Duplicate/);
assert.throws(()=>api.read('{"__proto__":{}}'));
assert.throws(()=>api.read(JSON.stringify(api.create()).replace('"template"', '"other"')));
for (const bad of ['../file','..','con','lpt0','a/b','a.b','9bad','also-bad'])assert.ok(!api.safe(bad));
for(const bad of ['0','12345678a','zzzzzzzz','ffffffff','00000000'])assert.ok(!api.hex(bad));
console.log('Pack Studio examples, product IDs, '+globalThis.ViceRacks.length+' catalog presets and import checks passed.');
