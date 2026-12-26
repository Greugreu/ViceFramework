// SPDX-License-Identifier: MPL-2.0
// No network, runtime SDK or filesystem access. Node also runs these checks in tests.
globalThis.VicePack = (() => {
  'use strict';
  const token = /^(?!(?:con|prn|aux|nul|(?:lpt|com)\d)$)[a-z][a-z0-9_]{0,23}$/;
  const entry = /^(?!(?:con|prn|aux|nul|(?:lpt|com)\d)$)[a-z0-9][a-z0-9-]{2,47}$/;
  const hex = s => typeof s === 'string' && /^[a-f0-9]{8}$/i.test(s) && !/^(?:0{8}|f{8})$/i.test(s);
  const bytes = s => new TextEncoder().encode(s).length;
  const safe = s => typeof s === 'string' && token.test(s);
  const title = (s,n=64) => typeof s === 'string' && s.length && bytes(s)<=n && !/(^ | $|[\u0000-\u001f\u007f\ud800-\udfff])/u.test(s);
  const namespace = s => typeof s==='string' && s.split('.').length===2 && s.split('.').every(safe);
  const serialize = p => JSON.stringify(p,null,2)+'\n';
  // Both resource stems and product keys are restricted to ASCII.
  function hash(ascii) {
    let n=0;
    for (const c of ascii.toLowerCase()) {
      n=(n+c.charCodeAt(0))>>>0;
      n=(n+(n<<10))>>>0; n^=n>>>6;
    }
    n=(n+(n<<3))>>>0; n^=n>>>11;
    return ((n+(n<<15))>>>0).toString(16).padStart(8,'0').toUpperCase();
  }
  const id = (ns,key) => hash('vf.'+ns+'.'+key);
  const productId = (ns,x) => x.source?.type==='provider'
    ? (hex(x.source.kit)?x.source.kit.toUpperCase():'') : id(ns,x.id);
  // The model stem, its base-name ID and the three detail levels come from
  // one definition shared by the tree, checker and ZIP writer.
  function models(p) {
    const uses=new Map();
    for(const x of p.items) if (x.source.type==='model') {
      for (const [fit,key] of Object.entries(x.source.fits)){
        if(!uses.has(key))uses.set(key,[]);
        uses.get(key).push({name:x.name,finish:x.finish,fit});
      }
    }
    const prefix='vf_'+p.namespace.replace('.','_')+'_';
    return [...uses.keys()].sort().map(key=>{
      const stem=prefix+key, id=hash(stem);
      const files=['','+hi','+lo'].map(level=>{
        const name=stem+level+'.zdd';
        return {name,path:'models/'+name,stem,id,level:level||'Base'};
      });
      return {stem,id,files,uses:uses.get(key)};
    });
  }
  const files=p=>['wardrobe.json', ...models(p).flatMap(m=>m.files.map(f=>f.path))];
  const exact=(obj,keys)=>obj && typeof obj==='object' && !Array.isArray(obj) &&
    Object.keys(obj).sort().join('\0')===keys.split(' ').sort().join('\0') &&
    keys.split(' ').every(k=>Object.hasOwn(obj,k));
  function validate(p) {
    const issues=[];
    if(!exact(p,'version namespace author items') || p.version!==1 || !Array.isArray(p.items))
      return ['Open a version 1 clothing pack with a namespace, author and items.'];
    if(!namespace(p.namespace)) issues.push('Use creator.collection with lowercase letters, numbers and underscores.');
    if(!title(p.author,80)) issues.push('Enter an author of up to 80 UTF-8 bytes.');
    if(p.items.length<1||p.items.length>24) return [...issues,'A pack holds 1 to 24 items.'];
    const ids=new Set(), names=new Set(), sources=[];
    p.items.forEach((x,index)=>{
      const err=msg=>issues.push('Item '+(index+1)+' · '+msg);
      if(!exact(x,'id actor name finish template price shop source') ||
         !exact(x.shop,'supplier rack anchor')) return err('Check the item and shop fields.');
      if(!safe(x.id))err('Use a lowercase item key of 1–24 characters starting with a letter.');
      if(!title(x.name)||!title(x.finish)||x.name===x.finish)err('Give the name and finish distinct labels up to 64 UTF-8 bytes.');
      if(!['lucia','jason'].includes(x.actor))err('Select an actor.');
      if(!Number.isInteger(x.price)||x.price<1||x.price>10000000)err('Set a whole dollar price from 1 to 10,000,000.');
      if(![x.template,...Object.values(x.shop)].every(hex))err('Use eight hexadecimal digits for each catalog ID.');
      sources.push(x.template,x.shop.anchor);
      if(safe(x.id)&&namespace(p.namespace)){
        const key=productId(p.namespace,x);
        if(names.has(x.id))err('Choose a distinct item key.');
        names.add(x.id);
        if(!hex(key)||key==='CD85E7CC'||ids.has(key))err('Choose a valid, distinct product ID.');
        ids.add(key);
      }
      const src=x.source;
      if(src?.type==='model' && (exact(src,'type fits')||exact(src,'type fits material')) && src.fits && typeof src.fits==='object' && !Array.isArray(src.fits)){
        if(Object.hasOwn(src,'material')){
          if(!hex(src.material)||String(src.material).toUpperCase()===String(x.template).toUpperCase())
            err('Use a compatible material kit or leave it blank for the template fabric.');
          sources.push(src.material);
        }
        const keys=Object.keys(src.fits);
        if(!keys.length || keys.length>32 || !(keys.length===1&&keys[0]==='all')&&
           (!keys.every(hex)||new Set(keys.map(k=>k.toUpperCase())).size!==keys.length))
          err('Enter all or a distinct ID for each fitting state.');
        if(!Object.values(src.fits).every(safe))err('Enter a lowercase model name without a path or extension.');
      }else if(src?.type==='provider'&&exact(src,'type kit module')){
        if(!safe(src.module))err('Enter the provider module name in lowercase, without the .asi extension.');
        if(!hex(src.kit))err('Enter the provider’s eight-digit kit ID.');
      }else if(src?.type==='modmee'&&exact(src,'type entry appearance')){
        if(!['plain','picture'].includes(src.appearance)||typeof src.entry!=='string'||!entry.test(src.entry))
          err('Choose a Modmee entry ID and appearance.');
      }else if(['kit','restyle'].includes(src?.type)&&exact(src,'type kit')){
        if(!hex(src.kit)||String(src.kit).toUpperCase()===String(x.template).toUpperCase())
          err('Enter a source kit distinct from the template.');
        sources.push(src.kit);
      }else err('Check the garment source and its fields.');
    });
    if(sources.some(key=>typeof key==='string'&&ids.has(key.toUpperCase())))issues.push('A product ID overlaps a source.');
    if(!issues.length){
      const required=models(p);
      if(required.length>32)issues.push('Use up to 32 model sets per pack.');
      for(const {stem,id} of required)
        if(!hex(id))issues.push('Reserved internal ID for '+stem+'. Change the model key.');
    }
    if(bytes(serialize(p))>65536)issues.push('The manifest is larger than 64 KiB.');
    return issues;
  }
  // JSON.parse alone quietly discards repeated keys. Check decoded property
  // names on the original token stream before permitting an import.
  function read(text){
    if(bytes(text)>65536)throw Error('Choose a manifest of 64 KiB or less.');
    const data=JSON.parse(text.replace(/^\uFEFF/,''));
    const stack=[];
    for(const m of text.matchAll(/"(?:\\.|[^"\\])*"\s*:|"(?:\\.|[^"\\])*"|[{}]/g)){
      const t=m[0];
      if(t==='{')stack.push(new Set());
      else if(t==='}')stack.pop();
      else if(t.endsWith(':')){
        const key=JSON.parse(t.slice(0,-1)),keys=stack.at(-1);
        if(keys.has(key))throw Error('Duplicate field '+key);
        keys.add(key);
      }
    }
    const errors=validate(data);
    if(errors.length)throw Error(errors[0]);
    return data;
  }
  function create(){
    return {version:1,namespace:'atelier.tidal',author:'Atelier',
      items:[{id:'wrap',actor:'lucia',name:'Tidal Wrap',finish:'Midnight',template:'DF709AA2',price:539,
        shop:{supplier:'9156F9F0',rack:'97B486C5',anchor:'DF709AA2'},source:{type:'model',fits:{all:'wrap'}}}]};
  }
  function duplicate(p,index){
    const x=JSON.parse(JSON.stringify(p.items[index]));
    let i=2;
    const base=x.id.slice(0,20);
    do{x.id=base+'_'+i++;}while(p.items.some(r=>r.id===x.id));
    x.finish='New finish';
    p.items.push(x);
    return p.items.length-1;
  }
  return {id,productId,hash,serialize,validate,read,models,files,create,duplicate,hex,namespace,safe};
})();
