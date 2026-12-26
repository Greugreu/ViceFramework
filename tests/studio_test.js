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
