// SPDX-License-Identifier: MPL-2.0
// Offline counterpart of src/files.cpp and src/archive.cpp. No filesystem paths,
// third-party libraries or network access. Only the manifest defines ZIP members.
globalThis.ViceArchive = (() => {
  'use strict';
  const api = globalThis.VicePack;
  const encoder = new TextEncoder();
  const MiB = 1024 * 1024;
  const chunkSize = MiB / 4;
  const limit = 256 * MiB;
  const crcTable = Uint32Array.from({length: 256}, (_, n) => {
    for (let bit = 0; bit < 8; ++bit) n = (n >>> 1) ^ ((n & 1) ? 0xedb88320 : 0);
    return n;
  });
  function updateCrc(crc, bytes) {
    for (let i = 0; i < bytes.length; ++i)
      crc = (crc >>> 8) ^ crcTable[(crc ^ bytes[i]) & 255];
    return crc;
  }

  function plan(pack) {
    const issues = api.validate(pack);
    if (issues.length) throw Error(issues[0]);
    const models = api.models(pack);
    const dependencies = new Set();
    for (const {source: s} of pack.items) {
      if (s.type === 'provider') dependencies.add('VISE + '+s.module+'.asi · provider kit '+s.kit.toUpperCase());
      if (s.type === 'modmee') dependencies.add('VISE + Modmee · '+s.entry+' ('+s.appearance+')');
      if (s.type !== 'provider' && (s.kit || s.material)) dependencies.add((s.type === 'kit' ? 'Resident kit ' : 'Material kit ')+(s.kit || s.material));
    }
    return {
      manifest: api.serialize(pack), filename: pack.namespace+'.zip', items: pack.items.length,
      prefix: 'plugins/ViceFramework/packs/'+pack.namespace+'/', models,
      files: models.flatMap(m => m.files), dependencies: [...dependencies]
    };
  }

  // A new selection can repair just one level. Never silently choose between
  // two files with the same required name in a single selection.
  function select(spec, selection, files, folder = false) {
    const expected = new Set(spec.files.map(f => f.name));
    const seen = new Set();
    let ignored = 0;
    for (const file of files) {
      const parts = (file.webkitRelativePath || '').split('/');
      const direct = (parts.length === 2 || (parts.length === 3 && parts[1] === 'models')) &&
        parts.at(-1) === file.name && parts.every(p => p && p !== '.' && p !== '..');
      const name = file.name.toLowerCase();
      if ((folder && !direct) || !/^[a-zA-Z0-9_+.]+$/.test(file.name) || !expected.has(name)) {
        ++ignored;
        continue;
      }
      if (seen.has(name)) {
        selection.set(name, {error: 'Duplicate file. Select just one copy of this level.'});
      } else if (!Number.isSafeInteger(file.size) || file.size < 160 || file.size > 64 * MiB) {
        selection.set(name, {error: 'Use a file between 160 bytes and 64 MiB.'});
      } else {
        selection.set(name, {file});
      }
      seen.add(name);
    }
    return {matched: seen.size, ignored};
  }

  function stats(spec, selection) {
    let checked = 0, missing = 0, failed = 0, size = 0;
    for (const {name} of spec.files) {
      const row = selection.get(name);
      if (!row) ++missing;
      else if (row.error) ++failed;
      else {
        size += row.file.size;
        if (row.crc !== undefined) ++checked;
      }
    }
    const total = spec.files.length;
    return {checked, missing, failed, total, size, over: size > limit,
      pending: total - missing - checked - failed, ready: size <= limit && checked === total};
  }

  function header(bytes, size) {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (view.getUint32(0, true) !== 0x38435352) throw Error('Expected a loose RSC8 model.');
    const sys = view.getUint32(8, true), gpu = view.getUint32(12, true);
    if (view.getUint32(4, true) !== 0x1fb1 || (sys & 15) !== 11 || (gpu & 15) !== 1)
      throw Error('Re-export as an uncompressed B1 garment.');
    const system = sys - 11, graphics = gpu - 1;
    if (system < 128 || !graphics || 16 + system + graphics !== size)
      throw Error('Section sizes disagree with the file length. Re-export the complete model.');
    return 16 + system;
  }

  // Keep the rolling four-byte window between chunks. An ID in the header or
  // graphics block cannot substitute for the single ID in the system block.
  async function scan(file, id, capture, signal, progress) {
    const key = parseInt(id, 16);
    const parts = [];
    let crc = 0xffffffff, window = 0, end = 0, found = false;
    for (let offset = 0; offset < file.size; offset += chunkSize) {
      signal?.throwIfAborted();
      const until = Math.min(file.size, offset + chunkSize);
      const bytes = new Uint8Array(await file.slice(offset, until).arrayBuffer());
      signal?.throwIfAborted();
      if (bytes.length !== until - offset) throw Error('Incomplete file. Select the model again.');
      if (!offset) end = header(bytes, file.size);
      const stop = Math.min(bytes.length, end - offset);
      for (let i = offset ? 0 : 16; i < stop; ++i) {
        window = (window >>> 8) | (bytes[i] << 24);
        if (offset + i < 19 || (window >>> 0) !== key) continue;
        if (found) throw Error('Internal ID '+id+' appears more than once. Re-export with one base name.');
        found = true;
      }
      crc = updateCrc(crc, bytes);
      if (capture) parts.push(bytes);
      progress?.(bytes.length);
    }
    if (!found) throw Error('Missing internal ID '+id+'. Re-export using the base stem above.');
    return {crc: (crc ^ 0xffffffff) >>> 0, data: capture ? new Blob(parts) : undefined};
  }

  async function read(row, req, capture, options) {
    try {
      const result = await scan(row.file, req.id, capture, options.signal, options.progress);
      if (capture && row.crc !== result.crc)
        throw Error('Contents changed since validation. Select the file again.');
      row.crc = result.crc;
      return result;
    } catch (error) {
      options.signal?.throwIfAborted();
      row.error = error instanceof DOMException ? 'File unavailable or changed. Select it again.' : error.message;
      if (capture) throw Error(req.name+' · '+row.error);
    }
  }

  async function check(spec, selection, options = {}) {
    if (stats(spec, selection).over) throw Error('Models exceed 256 MiB. Split this collection into smaller packs.');
    for (const req of spec.files) {
      const row = selection.get(req.name);
      if (row && !row.error && row.crc === undefined) {
        await read(row, req, false, options);
        options.signal?.throwIfAborted();
        options.checked?.(req);
      }
    }
    return stats(spec, selection);
  }

  // Classic ZIP, stored (method 0) with a data descriptor, fixed DOS date and
  // no permissions or source paths. Matches the native writer byte for byte.
  function record(length, ...fields) {
    const data = new Uint8Array(length);
    const view = new DataView(data.buffer);
    let at = 0;
    for (const [width, value] of fields) {
      if (width === 4) view.setUint32(at, value, true);
      else view.setUint16(at, value, true);
      at += width;
    }
    return data;
  }

  function archive(prefix) {
    const local = [], central = [];
    let offset = 0, centralSize = 0, count = 0;
    function add(path, data, crc) {
      const name = encoder.encode(prefix+path);
      const n = data.size;
      const fields = [[2,20], [2,8], [2,0], [2,0], [2,33]];
      const head = record(30, [4,0x04034b50], ...fields, [4,0], [4,0], [4,0], [2,name.length]);
      const tail = record(16, [4,0x08074b50], [4,crc], [4,n], [4,n]);
      const entry = record(46, [4,0x02014b50], [2,20], ...fields, [4,crc], [4,n], [4,n],
        [2,name.length], [2,0], [2,0], [2,0], [2,0], [4,0], [4,offset]);
      local.push(head, name, data, tail);
      central.push(entry, name);
      offset += head.length + name.length + n + tail.length;
      centralSize += entry.length + name.length;
      ++count;
    }
    function finish() {
      const end = record(22, [4,0x06054b50], [2,0], [2,0], [2,count], [2,count],
        [4,centralSize], [4,offset]);
      return new Blob([...local, ...central, end], {type:'application/zip'});
    }
    return {add, finish};
  }

  async function build(pack, selection, options = {}) {
    const spec = plan(pack);
    const rows = new Map(selection);
    options.signal?.throwIfAborted();
    if (!stats(spec, rows).ready) throw Error('Check every required model before building the ZIP.');
    const zip = archive(spec.prefix);
    const text = encoder.encode(spec.manifest);
    const manifestCrc = (updateCrc(0xffffffff, text) ^ 0xffffffff) >>> 0;
    zip.add('wardrobe.json', new Blob([text]), manifestCrc);
    for (const req of spec.files) {
      // Recheck the exact bytes that go into the snapshot, even after a valid
      // earlier check. Updating a file on disk must not silently change a ZIP.
      const {data, crc} = await read(rows.get(req.name), req, true, options);
      options.signal?.throwIfAborted();
      zip.add(req.path, data, crc);
    }
    return zip.finish();
  }

  return {plan, select, stats, check, build};
})();
