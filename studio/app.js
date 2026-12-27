// SPDX-License-Identifier: MPL-2.0
(() => {
  'use strict';
  const $ = id => document.getElementById(id);
  const api = globalThis.VicePack;
  const racks = globalThis.ViceRacks;
  const types = {model:'Model', modmee:'Modmee', restyle:'Material', kit:'Kit', provider:'Native provider'};
  const hints = {
    model:'Use your own rigged mesh. Export base, +hi and +lo ZDDs for each new shape. The template supplies fit rules and default fabric.',
    kit:'The kit must be loaded by another provider. Use the same character and clothing layer as the template.',
    restyle:'The donor provides the material and color. The template keeps its mesh, normals and drape. Use compatible shaders. A label change alone does not change the fabric.',
    provider:'Choose a VISE plugin that exports a ViceFramework garment table. Its existing kit ID becomes the product ID. Install the plugin separately.',
    modmee:'Use the ID shown by ViceFramework modmee. The selected kit must be active in Modmee. Picture requires the textured version.'
  };
  let pack=api.create(), index=0, dirty=false, timer;
  const drafts=new WeakMap();
  const item=()=>pack.items[index];
  const val=(id,text)=>{$(id).value=text;};
  const text=(id,content)=>{$(id).textContent=content;};
  const node=(type,content)=>{const a=document.createElement(type);a.textContent=content;return a;};
  const builder=globalThis.ViceBuilder({getPack:()=>pack,save,refresh:preview});
  function save(blob,name){
    const url=URL.createObjectURL(blob), link=document.createElement('a');
    link.href=url;link.download=name;document.body.append(link);link.click();link.remove();
    setTimeout(()=>URL.revokeObjectURL(url),30000);
    dirty=false;
    toast(name==='wardrobe.json'?'Save wardrobe.json in the '+pack.namespace+' folder.':
      'Download started for '+name+'. Extract it at the VODKA root.');
  }
  function toast(message){
    clearTimeout(timer);
    text('toast',message);$('toast').hidden=false;
    timer=setTimeout(()=>{$('toast').hidden=true;},5700);
  }
  async function ask(message){
    const dialog=$('question');
    dialog.returnValue='cancel';
    text('questionText',message);
    return new Promise(resolve=>{
      dialog.addEventListener('close',()=>resolve(dialog.returnValue==='ok'),{once:true});
      dialog.showModal();
    });
  }
  function draft(x){
    if(!drafts.has(x)){
      const s=x.source;
      const all=s.type!=='model'||Object.hasOwn(s.fits,'all');
      const stem=s.type==='model'?Object.values(s.fits)[0]:x.id;
      drafts.set(x,{type:s.type,mode:all?'all':'per',rows:all?[['44E21C90',stem]]:Object.entries(s.fits),
        stem,material:s.material||'',entry:s.entry||'',appearance:s.appearance||'plain',kit:s.kit||'',module:s.module||''});
    }
    return drafts.get(x);
  }
  function build(x){
    const d=draft(x);
    if(d.type==='model'){
      x.source={type:'model',fits:d.mode==='all'?{all:d.stem}:Object.fromEntries(d.rows)};
      if(d.material)x.source.material=d.material;
    }
    else if(d.type==='provider') x.source={type:'provider',module:d.module,kit:d.kit};
    else if(d.type==='modmee') x.source={type:'modmee',entry:d.entry,appearance:d.appearance};
    else x.source={type:d.type,kit:d.kit};
  }
  function validate(){
    const errors=api.validate(pack);
    pack.items.forEach((x,i)=>{
      const d=draft(x);
      if(d.type!=='model'||d.mode!=='per')return;
      if(d.rows.some(([s])=>!api.hex(s))||new Set(d.rows.map(([s])=>s.toUpperCase())).size!==d.rows.length)
        errors.push('Item '+(i+1)+' · Each fit needs its own eight-digit ID.');
    });
    return errors;
  }
  function list(){
    const nav=$('items');
    nav.replaceChildren();
    pack.items.forEach((x,i)=>{
      const button=node('button','');
      button.append(node('span',String(i+1).padStart(2,'0')));
      const details=node('div',x.name||'Untitled item');
      details.append(node('small',x.finish||'No finish'));
      const {actual,error}=api.placement(x);
      const role=node('small',error?'Check layer':api.layers[actual||'auto'][0]);
      role.className=error?'layerTag conflict':'layerTag';
      details.append(role);
      button.append(details);
      if(i===index)button.setAttribute('aria-current','true');
      button.addEventListener('click',()=>{index=i;render();nav.children[i].focus({preventScroll:true});});
      nav.append(button);
    });
    text('counter',pack.items.length+' / 24');
    $('new').disabled=$('duplicate').disabled=pack.items.length>=24;
    $('remove').disabled=pack.items.length===1;
  }
  function preset(x){
    return racks.find(r=>r[0]===x.actor&&r[3]===x.shop.supplier.toUpperCase()&&
      r[4]===x.shop.rack.toUpperCase()&&r[5]===x.shop.anchor.toUpperCase());
  }
  function options(x){
    const found=preset(x);
    const select=$('preset');
    select.replaceChildren();
    racks.forEach((r,i)=>{
      if(x.actor===r[0]) select.add(new Option(r[1]+' / '+r[2],String(i)));
    });
    select.add(new Option('Custom catalog IDs','custom'));
    val('preset',found?String(racks.indexOf(found)):'custom');
    $('advanced').open=!found;
  }
  function choose(r){
    const x=item();
    x.shop={supplier:r[3],rack:r[4],anchor:r[5]};x.template=r[5];
    for(const field of ['supplier','rack','anchor'])val(field,x.shop[field]);
    val('template',x.template);
    options(x);changed();
  }
  function barcode(id){
    const bars=$('bars');bars.replaceChildren();
    let left=0;
    for(const ch of id){
      const k=parseInt(ch,16);
      for(let i=0;i<4;i++){
        const w=((k>>i)&1)?3:1;
        const line=document.createElementNS(bars.namespaceURI,'rect');
        line.setAttribute('width',w);line.setAttribute('height','36');line.setAttribute('x',left);
        bars.append(line);left+=w+(i%2?1:2);
      }
    }
    if(left)bars.setAttribute('viewBox','0 0 '+left+' 36');
  }
  for(const [key,[name]] of Object.entries(api.layers))$('layer').add(new Option(name,key));
  function showLayer(x){
    const {actual,known,error,suggestion}=api.placement(x);
    const [label,explain]=api.layers[actual||'auto'];
    const automatic=!x.layer||x.layer==='auto';
    text('layerName',error?'Check this combination':automatic&&known?'Detected · '+label:
      known?'Matches template':'Check in game');
    text('layerHint',error||(!known?'The game will verify this custom template. ': '')+explain);
    $('layer').setAttribute('aria-invalid',error?'true':'false');
    const preserve=x.coverage==='preserve_torso', supported=api.coverageAllowed(x);
    val('coverage',x.coverage||'template');
    $('coverage').disabled=!supported&&!preserve;
    $('coverage').options[1].disabled=!supported;
    $('coverage').setAttribute('aria-invalid',preserve&&!supported?'true':'false');
    text('coverageHint',!supported?
      (preserve?'Choose Use template for this item. ':'')+'Preserve torso works with model or material variants of tops, outerwear and one-pieces.':
      preserve?'Keep the torso visible under sheer fabric. The adapter checks the template in game.':
        'Use the template’s body visibility. For sheer fabric, choose Preserve torso.');
    $('matchLayer').hidden=!suggestion;
    text('matchLayer',suggestion?'Use '+suggestion[1]+' / '+suggestion[2]+' template and rack':'');
  }
  // Selection is keyed by the item object so a renamed or duplicated
  // finish cannot accidentally inherit another item's test selection.
  const trying=new Map();
  const roleOrder=['outerwear','top','one_piece','under_top','bottom','under_bottom','accessory'];
  function showPlan(message=''){
    const actor=item().actor;
    const pieces=pack.items.filter(x=>x.actor===actor);
    const stamp=x=>[x.actor,api.placement(x).actual,x.template.toUpperCase()].join('/');
    for(const [x,identity] of trying){
      if(!pack.items.includes(x)||identity!==stamp(x)||api.placement(x).error)trying.delete(x);
    }
    if($('outfit').hidden)return;
    const target=$('tryPieces');
    const order=x=>{
      const at=roleOrder.indexOf(api.placement(x).actual);
      return at===-1?roleOrder.length:at;
    };
    const count=pieces.filter(x=>trying.has(x)).length;
    const name=actor==='lucia'?'Lucia':'Jason';
    text('planTitle',name+' · '+count+(count===1?' piece':' pieces'));
    $('clearOutfit').disabled=!count;
    const worn=pieces.filter(x=>trying.has(x));
    const notes=[];
    for(const outer of worn){
      for(const inner of worn.slice(0,worn.indexOf(outer))){
        if(api.fitIssue(outer,inner)==='group')
          notes.push((outer.name||outer.id)+' and '+(inner.name||inner.id)+
            ' share a group in the standard fit. Check another fit or template in game.');
      }
    }
    $('planResult').classList.toggle('fitWarning',notes.length>0);
    text('planResult',[message||(count?'':'Choose a piece to start.'),...notes].filter(Boolean).join(' '));
    const scroll=target.scrollTop;
    target.replaceChildren();
    for(const x of pieces.sort((a,b)=>order(a)-order(b))){
      const {actual,error,known}=api.placement(x);
      const button=node('button','');
      const caption=x.name||x.id||'Untitled item';
      const label=error?'Check layer':actual?api.layers[actual][0]:'Choose a layer';
      button.type='button';
      button.disabled=!!error||!actual;
      button.dataset.item=String(pack.items.indexOf(x));
      button.setAttribute('aria-pressed',String(trying.has(x)));
      button.append(node('span',caption),node('small',label+' · '+(x.finish||'New finish')+
        (!known&&actual&&!error?' · Custom template':'')));
      button.onclick=()=>{
        const before=[...trying.keys()];
        const after=api.tryLayer(before,x);
        const removed=before.filter(y=>!after.includes(y));
        for(const y of removed)trying.delete(y);
        const chosen=after.includes(x);
        if(chosen)trying.set(x,stamp(x));
        const feedback=!chosen?'Removed '+caption+'.':removed.length?
          caption+' replaces '+removed.map(y=>y.name||y.id).join(' and ')+'.':'Added '+caption+'.';
        const exclusive=removed.some(y=>api.fitIssue(x,y)==='slot');
        showPlan(feedback+(exclusive?' Both templates need the same physical slot.':''));
        target.querySelector('[data-item="'+button.dataset.item+'"]').focus({preventScroll:true});
      };
      target.append(button);
    }
    target.scrollTop=scroll;
  }
  $('clearOutfit').onclick=()=>{
    for(const x of trying.keys())if(x.actor===item().actor)trying.delete(x);
    showPlan('Outfit cleared. Your pack is unchanged.');
    $('showOutfit').focus({preventScroll:true});
  };
  function preview(){
    const x=item(), issues=validate(), selected=preset(x);
    showLayer(x);showPlan();
    const id=api.namespace(pack.namespace)&&api.safe(x.id)?api.productId(pack.namespace,x):'';
    text('sku',id||'—');barcode(id);
    text('previewActor',x.actor);
    text('previewType',types[x.source.type]);
    text('previewName',x.name||'Untitled item');
    text('previewFinish',x.finish||'Choose a finish');
    text('previewPrice',x.price?'$'+x.price.toLocaleString('en-US'):'—');
    text('previewShop',selected?selected[1]+' / '+selected[2]:'Custom shop');
    text('shopHint',x.shop.supplier.toUpperCase()==='0059FB7F'?
      'De’Luge supports shared stock. Older exclusive versions of SarongMaxi still block this retailer.':
      'Changing the shop preset also sets its stock template. Edit the template afterward for a different cut.');
    const files=api.files(pack);
    const status=issues.length?{text:issues[0]+(issues.length>1?' (+'+(issues.length-1)+' more)':''),bad:true}:
      builder.summary(pack);
    text('status',status.text);
    $('status').classList.toggle('bad',!!status.bad);
    $('checkModels').hidden=files.length===1;
    $('download').disabled=$('buildZip').disabled=$('checkModels').disabled=issues.length>0;
    text('json',JSON.stringify(pack,null,2));
    const tree=$('files');
    tree.replaceChildren(node('strong',(pack.namespace||'collection')+'/'));
    for (const f of files)tree.append(node('div',f));
  }
  function changed(){
    dirty=true;
    build(item());list();preview();
  }
  function rows(){
    const d=draft(item());
    $('fitRows').replaceChildren();
    d.rows.forEach((pair,i)=>{
      const row=node('div','');row.className='fit';
      for(let j=0;j<2;j++){
        const field=document.createElement('input');
        field.maxLength=j?24:8;field.spellcheck=false;field.value=pair[j];
        field.setAttribute('aria-label',(j?'Model key ':'Fit ID ')+(i+1));
        field.addEventListener('input',()=>{
          pair[j]=j?field.value:field.value.toUpperCase();changed();
        });
        row.append(field);
      }
      const del=node('button','×');
      del.setAttribute('aria-label','Remove fitting state '+(i+1));
      del.disabled=d.rows.length===1;
      del.onclick=()=>{d.rows.splice(i,1);rows();changed();};
      row.append(del);$('fitRows').append(row);
    });
    $('addFit').disabled=d.rows.length>=32;
  }
  function source(){
    const d=draft(item());
    for(const key of ['type','mode','stem','material','kit','module','entry','appearance'])val(key,d[key]);
    $('model').hidden=d.type!=='model';
    $('modmee').hidden=d.type!=='modmee';
    $('kitLabel').hidden=!['kit','restyle','provider'].includes(d.type);
    $('providerLabel').hidden=d.type!=='provider';
    $('stemLabel').hidden=d.mode!=='all';
    $('fitList').hidden=d.mode==='all';
    text('sourceHint',hints[d.type]);rows();
  }
  function render(){
    const x=item();
    val('namespace',pack.namespace);val('author',pack.author);
    val('key',x.id);
    val('layer',x.layer||'auto');
    for(const f of ['name','finish','template','price','actor'])val(f,x[f]);
    for(const f of ['supplier','rack','anchor'])val(f,x.shop[f]);
    options(x);source();list();preview();
    $('items').children[index].scrollIntoView({block:'nearest'});
  }
  for(const field of ['namespace','author','name','finish','key','template','price','supplier','rack','anchor']){
    $(field).oninput=()=>{
      let v=$(field).value;
      const x=item();
      if(['namespace','author'].includes(field))pack[field]=v;
      else if(['supplier','rack','anchor'].includes(field)){
        x.shop[field]=v.toUpperCase();
        const r=preset(x);
        val('preset',r?String(racks.indexOf(r)):'custom');
      }else if(field==='key')x.id=v;
      else if(field==='price')x.price=$(field).valueAsNumber;
      else x[field]=field==='template'?v.toUpperCase():v;
      changed();
    };
  }
  for(const field of ['type','mode','stem','material','kit','module','entry','appearance']){
    $(field).oninput=()=>{
      const d=draft(item());
      d[field]=['kit','material'].includes(field)?$(field).value.toUpperCase():$(field).value;
      if(field==='mode'&&d.mode==='per'&&d.rows.length===1)d.rows[0][1]=d.stem;
      if(field==='type'||field==='mode')source();
      changed();
    };
  }
  $('addFit').onclick=()=>{
    draft(item()).rows.push(['','']);rows();changed();
    $('fitRows').lastChild.firstChild.focus();
  };
  $('layer').onchange=()=>{
    if($('layer').value==='auto')delete item().layer;
    else item().layer=$('layer').value;
    changed();
  };
  $('coverage').onchange=()=>{
    if($('coverage').value==='template')delete item().coverage;
    else item().coverage=$('coverage').value;
    changed();
  };
  $('matchLayer').onclick=()=>{
    const r=api.placement(item()).suggestion;
    if(r)choose(r);
  };
  $('actor').onchange=()=>{
    item().actor=$('actor').value;
    const choices=racks.filter(r=>r[0]===item().actor);
    choose(choices.find(r=>r[6]===item().layer)||choices[0]);
  };
  $('preset').onchange=()=>{
    const choice=$('preset').value;
    if(choice==='custom'){$('advanced').open=true;$('supplier').focus();return;}
    choose(racks[Number(choice)]);
  };
  $('duplicate').onclick=()=>{
    if(validate().length){toast('Finish the current manifest before duplicating an item.');return;}
    index=api.duplicate(pack,index);dirty=true;render();$('finish').select();
    toast('Variant added. Choose a new source or appearance for a visual change.');
  };
  $('new').onclick=()=>{
    const fresh=api.create().items[0];let i=pack.items.length+1;
    fresh.name='New garment';fresh.finish='New finish';
    do{fresh.id='garment_'+i++;}while(pack.items.some(x=>x.id===fresh.id));
    fresh.source.fits.all=fresh.id;
    index=pack.items.push(fresh)-1;dirty=true;render();$('name').select();
  };
  $('remove').onclick=async()=>{
    if(pack.items.length>1&&await ask('Remove this item from the open pack?')){
      pack.items.splice(index,1);index=Math.max(0,index-1);dirty=true;render();
    }
  };
  $('load').onclick=()=>$('file').click();
  $('file').onchange=async()=>{
    const file=$('file').files[0];$('file').value='';
    if(!file)return;
    try{
      if(file.size>65536)throw Error('Choose a manifest of 64 KiB or less.');
      const bytes=await file.arrayBuffer();
      const p=api.read(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
      if(dirty&&!(await ask('Replace your unsaved edits with the selected pack?')))return;
      builder.reset();trying.clear();
      pack=p;index=0;dirty=false;render();toast('Opened '+pack.namespace);
    }catch(error){toast(error.message);}
  };
  $('download').onclick=()=>{
    if(validate().length)return;
    save(new Blob([api.serialize(pack)],{type:'application/json'}),'wardrobe.json');
  };
  const tabs={showJson:'json',showFiles:'files',showOutfit:'outfit'};
  for(const key of Object.keys(tabs)){
    $(key).onclick=()=>{
      for(const [button,pane] of Object.entries(tabs)){
        $(pane).hidden=button!==key;
        $(button).setAttribute('aria-pressed',String(button===key));
      }
      showPlan();
    };
  }
  window.addEventListener('beforeunload',event=>{
    if(dirty){event.preventDefault();event.returnValue='';}
  });
  render();
})();
