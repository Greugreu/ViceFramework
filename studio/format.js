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
  const layers = Object.freeze({
    auto:Object.freeze(["Automatic","Choose a garment template to infer its layer."]),
    under_top:Object.freeze(["Inner top","Wear this bra or bikini top under a compatible shirt."]),
    top:Object.freeze(["Top","Keep a chosen bra or bikini top when this garment is worn."]),
    outerwear:Object.freeze(["Outerwear","Use a coat or jacket template over compatible tops."]),
    under_bottom:Object.freeze(["Inner bottom","Wear this underwear or swimwear under compatible bottoms."]),
    bottom:Object.freeze(["Bottom","Keep chosen underwear or swimwear under pants, a skirt or shorts."]),
    one_piece:Object.freeze(["One-piece","Use both halves for a dress, jumpsuit or swimsuit. Keep compatible layers underneath."]),
    accessory:Object.freeze(["Accessory","Keep the template’s footwear or accessory slot independent of clothing."]),
  });
  function layerOf(key){
    if(!hex(key))return;
    const id=key.toUpperCase();
    return (globalThis.ViceRacks||[]).find(r=>r[5]===id)?.[6]||globalThis.ViceLayerAliases?.[id];
  }
  function placement(x){
    if(!x||!x.shop)return {error:'Choose a template and shop anchor.'};
    const target=Object.hasOwn(x,'layer')?x.layer:'auto';
    if(typeof target!=='string'||!Object.hasOwn(layers,target))return {error:'Choose a valid clothing layer.'};
    const cut=layerOf(x.template), anchor=layerOf(x.shop.anchor);
    const known=cut||anchor;
    const incompatible=cut&&anchor&&cut!==anchor;
    const actual=target==='auto'?known:target;
    const conflict=incompatible||(known&&known!==actual);
    const suggestion=(conflict||(!known&&actual&&(!hex(x.template)||!hex(x.shop.anchor))))&&(globalThis.ViceRacks||[]).find(r=>r[0]===x.actor&&r[6]===actual);
    const error=incompatible?'Choose a template and shop anchor for the same layer.':
      conflict?'This template or anchor uses '+layers[known][0]+'. Choose a matching rack or change the layer.':'';
    return {actual,known,conflict,suggestion,error};
  }
  function coverageAllowed(x){
    const role=placement(x).actual;
    // A hand-entered template can be unknown offline. The adapter checks
    // its actual slot and visibility maps before registering the garment.
    return ['model','restyle'].includes(x?.source?.type)&&(!role||['top','outerwear','one_piece'].includes(role));
  }
  const coverageIds=(ns,x)=>['torso_root','torso_style'].map(suffix=>hash('vf.private.'+ns+'.'+x.id+'.'+suffix));
  // An outfit is an editor-only set of alternatives. Never persist one
  // person's test choices in the products another player will install.
  function accessoryRack(item){
    // Known shoe templates are alternatives even when one uses the boot
    // slot. Custom templates have no reliable family until registration.
    const shoe=id=>['44C0C9B2','5356C6B2','2837B2DA','01732501','161FE7D1'].includes(id);
    return shoe(item.template.toUpperCase())||shoe(item.shop.anchor.toUpperCase())?
      'footwear':item.template.toUpperCase();
  }
  function fitIssue(a,b){
    if(a.actor!=='lucia'||a.actor!==b.actor||!hex(a.template)||!hex(b.template))return;
    const x=a.template.toUpperCase(), y=b.template.toUpperCase();
    for(const rule of globalThis.ViceFitRules||[]){
      if((rule.outerIds.includes(x)&&rule.innerIds.includes(y))||
         (rule.outerIds.includes(y)&&rule.innerIds.includes(x)))return rule.reason;
    }
  }
  function tryLayer(selected,x){
    const target=placement(x);
    if(target.error||!target.actual)return selected;
    if(selected.includes(x))return selected.filter(other=>other!==x);
    const replaces=(other)=>{
      if(other.actor!==x.actor)return false;
      if(fitIssue(other,x)==='slot')return true;
      const role=placement(other).actual;
      if(role===target.actual){
        return role!=='accessory'||accessoryRack(x)===accessoryRack(other);
      }
      const separate=key=>key==='top'||key==='bottom';
      return (target.actual==='one_piece'&&separate(role))||(role==='one_piece'&&separate(target.actual));
    };
    return [...selected.filter(other=>!replaces(other)),x];
  }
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
      const fields='id actor name finish template price shop source'+
        (x&&Object.hasOwn(x,'layer')?' layer':'')+(x&&Object.hasOwn(x,'coverage')?' coverage':'');
      if(!exact(x,fields)||!exact(x.shop,'supplier rack anchor'))return err('Check the item and shop fields.');
      if(!safe(x.id))err('Use a lowercase item key of 1–24 characters starting with a letter.');
      if(!title(x.name)||!title(x.finish)||x.name===x.finish)err('Give the name and finish distinct labels up to 64 UTF-8 bytes.');
      if(!['lucia','jason'].includes(x.actor))err('Select an actor.');
      if(!Number.isInteger(x.price)||x.price<1||x.price>10000000)err('Set a whole dollar price from 1 to 10,000,000.');
      if(![x.template,...Object.values(x.shop)].every(hex))err('Use eight hexadecimal digits for each catalog ID.');
      const layerIssue=placement(x).error;
      if(layerIssue)err(layerIssue);
      if(Object.hasOwn(x,'coverage')&&!['template','preserve_torso'].includes(x.coverage))
        err('Choose a valid torso coverage option.');
      if(x.coverage==='preserve_torso'&&!coverageAllowed(x))
        err('Preserve torso requires an original model or material variant for a top, outerwear or one-piece.');
      sources.push(x.template,x.shop.anchor);
      if(safe(x.id)&&namespace(p.namespace)){
        const key=productId(p.namespace,x);
        if(names.has(x.id))err('Choose a distinct item key.');
        names.add(x.id);
        if(!hex(key)||key==='CD85E7CC'||ids.has(key))err('Choose a valid, distinct product ID.');
        ids.add(key);
        if(x.coverage==='preserve_torso')for(const dep of coverageIds(p.namespace,x)){
          if(!hex(dep)||dep==='CD85E7CC'||ids.has(dep))err('A private coverage ID conflicts. Change the item key.');
          ids.add(dep);
        }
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
    // Older adapters reject extra fields. Omit explicit defaults even
    // when they came from a hand-authored file.
    for(const row of data.items){
      if(row.layer==='auto')delete row.layer;
      if(row.coverage==='template')delete row.coverage;
    }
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
  return {id,productId,hash,serialize,validate,read,models,files,create,duplicate,hex,namespace,safe,layers,placement,tryLayer,fitIssue,coverageAllowed,coverageIds};
})();
