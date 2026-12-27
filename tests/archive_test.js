// SPDX-License-Identifier: MPL-2.0
// Uses Node's built-in Blob. Only synthetic headers and filler ever enter the checks.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const exec = require('node:child_process').execFileSync;
require('../studio/racks.js');
require('../studio/format.js');
require('../studio/archive.js');
const api = globalThis.VicePack;
const zip = globalThis.ViceArchive;
const cli = path.resolve(process.argv[2]);
const examples = path.join(__dirname, '..', 'examples');
const example = name => api.read(fs.readFileSync(path.join(examples, 'example.'+name, 'wardrobe.json'), 'utf8'));
const model = example('original');
const handoff = example('original');
handoff.items[0].source = {type:'provider',module:'atelier',kit:'ebd00002'};
assert.deepEqual(api.validate(handoff),[]);
assert.equal(api.productId(handoff.namespace, handoff.items[0]),'EBD00002');
assert.deepEqual(zip.plan(handoff).dependencies,['VISE + atelier.asi · provider kit EBD00002']);
assert.deepEqual(zip.plan(handoff).files,[]);
for(const name of ['atelier.asi','../bad','Bad','con','']) {
  const invalid = structuredClone(handoff);
  invalid.items[0].source.module=name;
  assert.throws(()=>zip.plan(invalid),/provider module/);
}
api.duplicate(handoff,0);
assert.throws(()=>zip.plan(handoff),/distinct product/);
const spec = zip.plan(model);
const [base, hi, lo] = spec.files;
const id = parseInt(base.id, 16);

function fixture(req, system = 128, at = 16) {
  const b = Buffer.alloc(16 + system + 16);
  b.write('RSC8');
  b.writeUInt32LE(0x1fb1, 4);
  b.writeUInt32LE(system + 11, 8);
  b.writeUInt32LE(17, 12);
  b.writeUInt32LE(parseInt(req.id, 16), at);
  return b;
}
function file(name, data, webkitRelativePath = '') {
  return Object.assign(new Blob([data]), {name, webkitRelativePath});
}
const valid = r => file(r.name, fixture(r));

// The existing C++ writer is an independent byte-level oracle for directory,
// metadata, CRC, offsets, canonical file ordering and payloads.
async function equivalent(pack, large = true) {
  const plan = zip.plan(pack), rows = new Map();
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vf-zip-'));
  try {
    const dir = path.join(root, pack.namespace);
    fs.mkdirSync(path.join(dir, 'models'), {recursive:true});
    fs.writeFileSync(path.join(dir, 'wardrobe.json'), api.serialize(pack));
    const input = plan.files.map((req, i) => {
      // The four-byte hash in each level straddles a different chunk boundary.
      const b = large ? fixture(req, 262144, 262141 + (i % 3)) : fixture(req);
      b[b.length - 1] = i;
      fs.writeFileSync(path.join(dir, req.path), b);
      return file(req.name, b);
    });
    input.push(file('work.txt','private'), file('wardrobe.json','untrusted'));
    assert.equal(zip.select(plan, rows, input.reverse()).ignored, 2);
    assert.ok((await zip.check(plan, rows)).ready);
    let bytes = 0;
    const blob = await zip.build(pack, rows, {progress:n=>{ bytes += n; }});
    assert.equal(bytes, zip.stats(plan, rows).size);
    assert.equal(blob.type, 'application/zip');
    const actual = Buffer.from(await blob.arrayBuffer());
    const target = path.join(root, 'expected.zip');
    const report=exec(cli,['inspect',dir],{encoding:'utf8'}).split(/\r?\n/);
    for(const x of pack.items){
      const sku=api.productId(pack.namespace,x), role=api.placement(x).actual||'auto';
      assert.ok(report.some(s=>s.includes('['+sku+']')&&s.endsWith(' / layer '+role)&&
        s.includes(' / preserve_torso')===(x.coverage==='preserve_torso')),
        'CLI and Studio disagree for '+x.template+' on '+role);
    }
    exec(cli, ['pack', dir, target]);
    assert.ok(actual.equals(fs.readFileSync(target)), 'Studio differs from CLI for '+pack.namespace);
    assert.ok(actual.equals(Buffer.from(await (await zip.build(pack, rows)).arrayBuffer())));
    assert.ok(!actual.includes(Buffer.from('work.txt')));
    return plan;
  } finally {
    fs.rmSync(root, {recursive:true,force:true});
  }
}

async function invalid(data, reason) {
  const rows = new Map();
  zip.select(spec, rows, [file(base.name, data), valid(hi), valid(lo)]);
  const result = await zip.check(spec, rows);
  assert.equal(result.failed, 1);
  assert.equal(result.checked, 2);
  assert.match(rows.get(base.name).error, reason);
  await assert.rejects(zip.build(model, rows), /every required model/);
  zip.select(spec, rows, [valid(base)]);
  assert.ok((await zip.check(spec, rows)).ready);
}

async function main() {
  assert.equal(api.hash('garment_s01_skirttube_fr1_004_003'), 'DF709AA2');
  assert.equal(api.hash('VF_EXAMPLE_ORIGINAL_FLIGHT'), base.id);
  assert.equal(new Set(spec.files.map(f => f.id)).size, 1);
  assert.equal(spec.prefix, 'plugins/ViceFramework/packs/example.original/');
  assert.equal(spec.filename, 'example.original.zip');
  // Cross-check every known template in both directions. An explicit
  // assignment must validate, and automatic must infer the same layer.
  const cuts=[...globalThis.ViceRacks,...Object.entries(globalThis.ViceLayerAliases)
    .map(([id,role])=>['lucia','','','0059FB7F','6B1C6491',id,role])];
  for(let n=0;n<cuts.length;n+=24){
    const choices=api.create();
    choices.items=cuts.slice(n,n+24).map(([actor,,,supplier,rack,anchor,layer],i)=>({
      ...api.create().items[0],id:'item_'+i,actor,template:anchor,shop:{supplier,rack,anchor},layer,
    }));
    await equivalent(choices,false);
    for(const row of choices.items)delete row.layer;
    await equivalent(choices,false);
  }
  const sheer = example('layers');
  sheer.items[1].coverage='preserve_torso';
  await equivalent(sheer,false);
  sheer.items[1].source={type:'restyle',kit:'33333333'};
  await equivalent(sheer,false);
  for (const name of ['original','tailor','imports','resident','finishes','layers']) {
    const p = example(name);
    p.author = 'Atelier d’été · 夕';
    const result = await equivalent(p);
    if (name === 'tailor') {
      assert.equal(result.files.length, 12);
      assert.equal(result.models.length, 4);
      assert.equal(result.models.find(m=>m.stem.endsWith('_tide')).uses.length, 2);
      assert.equal(result.models.find(m=>m.stem.endsWith('_shell_mid')).uses[0].fit, '3015F998');
    }
    if (name === 'imports') assert.ok(result.dependencies.some(s=>s.includes('Modmee')));
  }
  const shared = api.create();
  api.duplicate(shared, 0);
  assert.equal((await equivalent(shared)).files.length, 3);
  const maximum = api.create();
  maximum.items[0].source.fits = Object.fromEntries(Array.from({length:32},(_,i)=>
    [(0x1234aaaa+i).toString(16),'fit_'+i]));
  assert.equal((await equivalent(maximum,false)).files.length, 96);
  api.duplicate(maximum,0);
  maximum.items[1].source.fits = {all:'overflow'};
  assert.throws(()=>zip.plan(maximum), /32 model sets/);
  const mixed = example('original');
  mixed.items.push({...example('imports').items[0],id:'linked'});
  const mixedPlan = await equivalent(mixed,false);
  assert.equal(mixedPlan.files.length,3);
  assert.match(mixedPlan.dependencies[0], /VISE.*Modmee.*harbor-cafef00d/);
  const rows = new Map();
  await assert.rejects(zip.build(model, rows), /every required model/);
  const extra = {name:'other.zdd',size:256,slice(){throw Error('unexpected read');}};
  assert.deepEqual(zip.select(spec, rows, [extra, valid(lo), valid(hi)]), {matched:2,ignored:1});
  assert.equal((await zip.check(spec, rows)).missing, 1);
  zip.select(spec, rows, [valid(base), file(base.name.toUpperCase(), fixture(base))]);
  assert.equal((await zip.check(spec, rows)).failed, 1);
  assert.match(rows.get(base.name).error, /Duplicate/);
  zip.select(spec, rows, [file(base.name.toUpperCase(), fixture(base))]);
  assert.ok((await zip.check(spec, rows)).ready);
  await assert.rejects(zip.build({...model,namespace:'../escape'}, rows), /creator.collection/);
  await assert.rejects(zip.build({...model,namespace:'different.pack'}, rows), /every required model/);
  await assert.rejects(zip.build({...model,author:'bad\ud800'}, rows), /author/);
  const folder = new Map();
  const inside = (req,prefix) => file(req.name, fixture(req), prefix+'/'+req.name);
  const batch = [inside(base,'folder/models'), inside(hi,'folder'), inside(lo,'folder'),
    inside(lo,'folder/backup'), inside(hi,'folder/models/subdir'), inside(lo,'folder/..')];
  assert.deepEqual(zip.select(spec, folder, batch, true), {matched:3,ignored:3});
  assert.ok((await zip.check(spec, folder)).ready);

  await invalid(Buffer.alloc(159), /160 bytes/);
  await invalid(Buffer.alloc(160), /RSC8/);
  await invalid(Object.assign(fixture(base), {4:0}), /B1/);
  await invalid(Object.assign(fixture(base), {8:128}), /B1/);
  await invalid(Object.assign(fixture(base), {12:16}), /B1/);
  await invalid(Object.assign(fixture(base), {12:1}), /Section sizes/);
  await invalid(Object.assign(fixture(base), {8:123,12:33}), /Section sizes/);
  const malformed = fixture(base);
  malformed.writeUInt32LE(0xfffffffb,8);
  await invalid(malformed, /Section sizes/);
  await invalid(Buffer.concat([fixture(base),Buffer.alloc(1)]), /Section sizes/);
  await invalid(fixture({...base,id:'ABCDEF01'}), new RegExp(base.id));
  await invalid(fixture(base,128,144), /Missing internal ID/); // graphics only
  await invalid(fixture(base,128,141), /Missing internal ID/); // crosses system end
  const repeated = fixture(base, 262144);
  repeated.writeUInt32LE(id,262142);
  await invalid(repeated, /more than once/);
  const last = fixture(base,128,140);
  last.writeUInt32LE(id,144); // the second occurrence is outside the system section
  zip.select(spec, rows, [file(base.name, last)]);
  assert.ok((await zip.check(spec, rows)).ready);

  const many = zip.plan(example('tailor')), batchRows = new Map();
  const huge = many.files.map(r=>({...extra, name:r.name, size:64*1024*1024}));
  zip.select(many, batchRows, huge.slice(0,4));
  assert.equal(zip.stats(many,batchRows).over, false);
  zip.select(many, batchRows, [huge[4]]);
  await assert.rejects(zip.check(many,batchRows), /256 MiB/);
  zip.select(many, batchRows, [{...huge[4],size:huge[4].size+1}]);
  assert.match(batchRows.get(huge[4].name).error, /64 MiB/);

  const cancelled = new AbortController();
  zip.select(spec, rows, [file(base.name,fixture(base,524288))]);
  await assert.rejects(zip.check(spec, rows, {signal:cancelled.signal,progress:()=>cancelled.abort()}),
    {name:'AbortError'});
  assert.equal(zip.stats(spec,rows).pending, 1);
  assert.ok((await zip.check(spec,rows)).ready);
  await assert.rejects(zip.build(model,rows,{signal:cancelled.signal}), {name:'AbortError'});
  const building = new AbortController();
  await assert.rejects(zip.build(model,rows,{signal:building.signal,progress:()=>building.abort()}),
    {name:'AbortError'});
  assert.ok(zip.stats(spec,rows).ready);

  // Simulate an export rewritten on disk with a still valid header and ID.
  const data = fixture(base);
  const changing = {name:base.name, size:data.length, slice:(a,b)=>new Blob([data.subarray(a,b)])};
  zip.select(spec, rows, [changing]);
  assert.ok((await zip.check(spec, rows)).ready);
  data[159] = 15;
  await assert.rejects(zip.build(model, rows), /Contents changed/);
  assert.equal(zip.stats(spec,rows).failed,1);
  zip.select(spec, rows, [{...changing, slice:()=>new Blob([data.subarray(0,150)])}]);
  assert.equal((await zip.check(spec,rows)).failed,1);
  assert.match(rows.get(base.name).error, /Incomplete/);
  zip.select(spec, rows, [{...changing, slice(){ throw new DOMException('unavailable','NotReadableError'); }}]);
  assert.equal((await zip.check(spec,rows)).failed,1);
  assert.match(rows.get(base.name).error, /unavailable/);
  console.log('Offline Studio model checks and ZIP parity passed.');
}

main().catch(e=>{ console.error(e); process.exitCode = 1; });
