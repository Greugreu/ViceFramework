// SPDX-License-Identifier: MPL-2.0
// The editor owns the manifest. File objects live only in this tab, keyed by
// the exact set of exported model names required by the current collection.
'use strict';
globalThis.ViceBuilder = ({getPack, save, refresh}) => {
  const zip = globalThis.ViceArchive;
  const $ = id => document.getElementById(id);
  const dialog = $('builder');
  const selection = new Map(), levels = new Map();
  let active, spec, namespace;
  const count = (n, label) => n+' '+label+(n===1?'':'s');
  const size = n => n<1024 ? n+' B' : n<1048576 ? (n/1024).toFixed(1)+' KiB' : (n/1048576).toFixed(1)+' MiB';
  const element = (tag, text) => {
    const node = document.createElement(tag);
    node.textContent = text;
    return node;
  };

  function reset() {
    selection.clear();
    namespace = undefined;
  }
  function summary(pack) {
    if (namespace !== pack.namespace) reset();
    namespace = pack.namespace;
    spec = zip.plan(pack);
    const names = new Set(spec.files.map(f => f.name));
    for (const name of selection.keys()) if (!names.has(name)) selection.delete(name);
    const s = zip.stats(spec, selection);
    if (!s.total) return {text:'Manifest ready. Check external dependencies in game.'};
    if (s.over) return {text:'Models exceed the 256 MiB pack limit.', bad:true};
    if (s.failed) return {text:'Check '+count(s.failed,'model file')+' in Build ZIP.', bad:true};
    if (s.ready) return {text:'Ready to package. All '+s.total+' model files checked.'};
    return {text:'Manifest ready. '+s.checked+' of '+s.total+' model files checked.'};
  }

  function showLevel(req) {
    const row = selection.get(req.name), node = levels.get(req.name);
    const badge = node.querySelector('span'), detail = node.querySelector('small');
    const ok = row && !row.error && row.crc !== undefined;
    node.className = 'level'+(row?.error?' failed':ok?' checked':'');
    badge.textContent = !row ? 'Missing' : row.error ? 'Check file' : ok ? 'Checked' : 'Pending';
    detail.textContent = row?.error || (row?.file ? size(row.file.size) : '');
    detail.hidden = !detail.textContent;
  }
  function list() {
    $('levels').replaceChildren();
    levels.clear();
    for (const model of spec.models) {
      const group = document.createElement('section');
      const label = element('div', '');
      label.append(element('code', model.stem), element('span', 'Internal ID '+model.id));
      const uses = model.uses.map(u=>u.name+' · '+u.finish+' · '+(u.fit==='all'?'All fits':'Fit '+u.fit));
      if (uses.length === 1) label.append(element('p',uses[0]));
      else {
        const details = element('details','');
        details.append(element('summary', 'Shared by '+uses.length+' finishes or fits'));
        for (const use of uses) details.append(element('p',use));
        label.append(details);
      }
      group.append(label);
      for (const req of model.files) {
        const row = element('div', '');
        row.append(element('code', req.name), element('small',''), element('span',''));
        levels.set(req.name, row);
        group.append(row);
        showLevel(req);
      }
      $('levels').append(group);
    }
  }

  function filter(remaining) {
    $('showRemaining').setAttribute('aria-pressed',String(remaining));
    $('showRemaining').textContent = remaining ? 'Show all files' : 'Show remaining';
    for (const group of $('levels').children) {
      for (const row of group.querySelectorAll('.level'))
        row.hidden = remaining && row.classList.contains('checked');
      group.hidden = remaining && !group.querySelector('.level:not([hidden])');
    }
  }

  function controls(message = '', failed = false) {
    const s = zip.stats(spec, selection), busy = !!active;
    for (const id of ['pickModels','pickFolder','clearModels','showRemaining']) $(id).disabled = busy;
    $('clearModels').hidden = !selection.size;
    $('showRemaining').hidden = s.total<=3 || !s.checked || s.checked===s.total;
    filter(!$('showRemaining').hidden && $('showRemaining').getAttribute('aria-pressed')==='true');
    $('progress').hidden = !busy || !s.total;
    $('back').textContent = busy ? 'Cancel' : 'Back';
    $('saveZip').disabled = busy || !s.ready;
    $('modelCount').textContent = s.checked+' / '+s.total+' files checked';
    $('buildState').classList.toggle('bad', failed || s.over || s.failed>0);
    if (!message) {
      if (s.over) message = 'Over 256 MiB. Split this pack into smaller collections.';
      else if (s.failed) message = 'Select corrected files to retry.';
      else if (s.missing) message = count(s.missing,'file')+' missing';
      else if (s.pending) message = count(s.pending,'file')+' pending';
      else message = s.total ? 'Ready · '+count(s.total,'file')+' · '+size(s.size) : 'Manifest ready';
    }
    $('buildState').textContent = message;
  }

  function close() {
    active?.abort();
    active = undefined;
    dialog.close();
    refresh();
  }
  async function run(building) {
    if (!dialog.open || active) return;
    const controller = active = new AbortController();
    const progress = $('progress');
    const s = zip.stats(spec, selection);
    progress.max = s.size || 1;
    progress.value = building ? 0 : [...selection.values()].reduce(
      (n,row)=>n+(row.crc !== undefined && !row.error ? row.file.size : 0), 0);
    controls(building ? 'Rechecking and packaging…' : 'Checking models…');
    const options = {
      signal: controller.signal,
      progress: n => {progress.value += n;},
      checked: showLevel
    };
    let error = '';
    try {
      if (building) {
        const blob = await zip.build(getPack(), selection, options);
        if (!controller.signal.aborted) {
          save(blob, spec.filename);
          close();
        }
      } else {
        await zip.check(spec, selection, options);
      }
    } catch (e) {
      error = e.message;
    } finally {
      if (controller === active) {
        active = undefined;
        for (const req of spec.files) showLevel(req);
        controls(error, !!error);
      }
    }
  }

  function open() {
    if (dialog.open || $('buildZip').disabled) return;
    $('archiveName').textContent = spec.filename+' · '+count(spec.items,'item').replace(' ','\u00a0');
    $('zipPath').textContent = spec.prefix;
    const sources = new Set(getPack().items.map(x=>x.source.type));
    const requirements = [];
    if (sources.has('modmee')) requirements.push('an active Modmee library');
    if (sources.has('provider')) requirements.push('the listed native provider plugins');
    $('adapterNote').textContent = requirements.length ?
      'Players need the VISE adapter and '+requirements.join(' and ')+'.' :
      'Players need one ViceFramework adapter.';
    if(getPack().items.some(x=>x.coverage==='preserve_torso'))
      $('adapterNote').textContent+=' Preserve torso requires ViceFramework 0.4.0 or later.';
    else if(getPack().items.some(x=>Object.hasOwn(x,'layer')))
      $('adapterNote').textContent+=' Use the layer-aware build. Version 0.2.0 cannot read explicit layers.';
    $('upload').hidden = !spec.files.length;
    $('manifestOnly').hidden = !!spec.files.length;
    $('requires').hidden = !spec.dependencies.length;
    $('dependencies').replaceChildren(...spec.dependencies.map(dep=>element('li',dep)));
    $('selectionNote').hidden = true;
    $('showRemaining').setAttribute('aria-pressed','false');
    $('drop').classList.remove('drag');
    list();
    controls();
    dialog.showModal();
    dialog.querySelector('.buildBody').scrollTop = 0;
    $(spec.files.length ? 'pickModels' : 'saveZip').focus({preventScroll:true});
    const s = zip.stats(spec, selection);
    if (s.pending && !s.over) run(false);
  }

  function choose(files, folder = false) {
    if (!dialog.open || active || !spec.files.length || !files.length) return;
    const {ignored, matched} = zip.select(spec, selection, files, folder);
    const note = $('selectionNote');
    note.hidden = !ignored;
    note.textContent = matched ? 'Skipped '+count(ignored,'unrelated file')+'. The ZIP uses only the listed files.' :
      'No matches. Use loose B1 ZDDs with the names below or choose the models folder. Previous selections are unchanged.';
    for (const req of spec.files) showLevel(req);
    if (matched) run(false);
  }

  $('buildZip').onclick = $('checkModels').onclick = open;
  $('closeBuilder').onclick = $('back').onclick = close;
  dialog.oncancel = event => {event.preventDefault(); close();};
  $('saveZip').onclick = () => run(true);
  $('showRemaining').onclick = () => filter($('showRemaining').getAttribute('aria-pressed')!=='true');
  $('clearModels').onclick = () => {
    selection.clear();
    $('selectionNote').hidden = true;
    list();
    controls();
    $('pickModels').focus();
  };
  $('pickFolder').hidden = !('webkitdirectory' in $('folder'));
  for (const [button, input] of [['pickModels','models'],['pickFolder','folder']]) {
    $(button).onclick = () => $(input).click();
    $(input).onchange = () => {
      choose($(input).files, input === 'folder');
      $(input).value = '';
    };
  }
  // Prevent a stray file drop from navigating away from unsaved edits.
  const drop = $('drop');
  document.addEventListener('dragover', event => {
    if (!event.dataTransfer.types.includes('Files')) return;
    event.preventDefault();
    const available = !active && dialog.open && drop.contains(event.target);
    event.dataTransfer.dropEffect = available ? 'copy' : 'none';
    drop.classList.toggle('drag', available);
  });
  drop.ondragleave = event => {
    if (!drop.contains(event.relatedTarget)) drop.classList.remove('drag');
  };
  document.addEventListener('drop', event => {
    if (!event.dataTransfer.types.includes('Files')) return;
    event.preventDefault();
    drop.classList.remove('drag');
    if (drop.contains(event.target)) choose(event.dataTransfer.files);
  });
  return {reset, summary};
};
