/* Minimal in-memory WASI (preview1) + Zangband world wrapper. Works in browsers and Node. */
(function (root) {
  const ENOENT = 44, EBADF = 8, ESUCCESS = 0;
  class ExitError extends Error { constructor(c) { super('exit ' + c); this.code = c; } }

  function unpack(buf) {
    const dv = new DataView(buf), files = new Map(), dec = new TextDecoder();
    let p = 0; const n = dv.getUint32(p, true); p += 4;
    for (let i = 0; i < n; i++) {
      const nl = dv.getUint16(p, true); p += 2;
      const name = dec.decode(new Uint8Array(buf, p, nl)); p += nl;
      const sz = dv.getUint32(p, true); p += 4;
      files.set(name, { data: new Uint8Array(buf.slice(p, p + sz)), size: sz }); p += sz;
    }
    return files;
  }

  function makeWasi(files, log) {
    let mem = null;
    const fds = new Map([[0, { std: 0 }], [1, { std: 1 }], [2, { std: 2 }], [3, { dir: true }]]);
    let nextFd = 4, outLine = ['', '', ''];
    const dv = () => new DataView(mem.buffer);
    const u8 = () => new Uint8Array(mem.buffer);
    const str = (p, l) => new TextDecoder().decode(u8().slice(p, p + l));
    const norm = s => s.replace(/^\.?\//, '').replace(/\/\.\//g, '/');
    const isDir = s => { if (s === '' || s === '.') return true; const pre = s.replace(/\/$/, '') + '/'; for (const k of files.keys()) if (k.startsWith(pre)) return true; return false; };
    const grow = (f, need) => { if (need <= f.data.length) return; const nd = new Uint8Array(Math.max(need, f.data.length * 2, 256)); nd.set(f.data.subarray(0, f.size)); f.data = nd; };
    const statOut = (ptr, type, size) => { const d = dv(); for (let i = 0; i < 64; i++) d.setUint8(ptr + i, 0); d.setUint8(ptr + 16, type); d.setBigUint64(ptr + 24, 1n, true); d.setBigUint64(ptr + 32, BigInt(size), true); };
    const imp = {
      args_get: () => 0, args_sizes_get: (a, b) => { dv().setUint32(a, 0, true); dv().setUint32(b, 0, true); return 0; },
      environ_get: () => 0, environ_sizes_get: (a, b) => { dv().setUint32(a, 0, true); dv().setUint32(b, 0, true); return 0; },
      clock_time_get: (id, prec, out) => { dv().setBigUint64(out, BigInt(Date.now()) * 1000000n, true); return 0; },
      random_get: (p, l) => { const a = u8(); for (let i = 0; i < l; i++) a[p + i] = Math.random() * 256 | 0; return 0; },
      proc_exit: c => { throw new ExitError(c); },
      fd_prestat_get: (fd, buf) => { if (fd !== 3) return EBADF; dv().setUint8(buf, 0); dv().setUint32(buf + 4, 1, true); return 0; },
      fd_prestat_dir_name: (fd, p, l) => { if (fd !== 3) return EBADF; u8()[p] = 47; return 0; },
      fd_fdstat_get: (fd, buf) => { const f = fds.get(fd); if (!f) return EBADF; const d = dv(); d.setUint8(buf, f.dir ? 3 : f.std !== undefined ? 2 : 4); d.setUint16(buf + 2, 0, true); d.setBigUint64(buf + 8, 0xffffffffffffffffn, true); d.setBigUint64(buf + 16, 0xffffffffffffffffn, true); return 0; },
      fd_fdstat_set_flags: () => 0,
      fd_filestat_get: (fd, buf) => { const f = fds.get(fd); if (!f) return EBADF; statOut(buf, f.dir ? 3 : f.file ? 4 : 2, f.file ? f.file.size : 0); return 0; },
      path_filestat_get: (fd, fl, p, l, buf) => { const n = norm(str(p, l)); const f = files.get(n); if (f) { statOut(buf, 4, f.size); return 0; } if (isDir(n)) { statOut(buf, 3, 0); return 0; } return ENOENT; },
      path_open: (dirfd, dfl, p, l, oflags, rb, ri, fdflags, outFd) => {
        const n = norm(str(p, l)); let f = files.get(n);
        if (!f) {
          if (isDir(n)) { const fd = nextFd++; fds.set(fd, { dir: true, name: n }); dv().setUint32(outFd, fd, true); return 0; }
          if (!(oflags & 1)) return ENOENT;
          f = { data: new Uint8Array(256), size: 0 }; files.set(n, f);
        } else if (oflags & 8) f.size = 0;
        const fd = nextFd++; fds.set(fd, { file: f, pos: 0, append: !!(fdflags & 1), name: n });
        dv().setUint32(outFd, fd, true); return 0;
      },
      fd_read: (fd, iovs, n, outN) => {
        const f = fds.get(fd); if (!f) return EBADF; if (!f.file) { dv().setUint32(outN, 0, true); return 0; }
        const d = dv(), m = u8(); let tot = 0;
        for (let i = 0; i < n; i++) { const b = d.getUint32(iovs + i * 8, true), len = d.getUint32(iovs + i * 8 + 4, true); const k = Math.max(0, Math.min(len, f.file.size - f.pos)); m.set(f.file.data.subarray(f.pos, f.pos + k), b); f.pos += k; tot += k; if (k < len) break; }
        d.setUint32(outN, tot, true); return 0;
      },
      fd_write: (fd, iovs, n, outN) => {
        const f = fds.get(fd); if (!f) return EBADF; const d = dv(), m = u8(); let tot = 0;
        for (let i = 0; i < n; i++) {
          const b = d.getUint32(iovs + i * 8, true), len = d.getUint32(iovs + i * 8 + 4, true); const chunk = m.slice(b, b + len);
          if (f.std !== undefined) { outLine[f.std] += new TextDecoder().decode(chunk); let k; while ((k = outLine[f.std].indexOf('\n')) >= 0) { log && log(outLine[f.std].slice(0, k)); outLine[f.std] = outLine[f.std].slice(k + 1); } }
          else if (f.file) { if (f.append) f.pos = f.file.size; grow(f.file, f.pos + len); f.file.data.set(chunk, f.pos); f.pos += len; f.file.size = Math.max(f.file.size, f.pos); }
          tot += len;
        }
        d.setUint32(outN, tot, true); return 0;
      },
      fd_seek: (fd, off, wh, out) => { const f = fds.get(fd); if (!f || !f.file) return EBADF; const o = Number(off); f.pos = wh === 0 ? o : wh === 1 ? f.pos + o : f.file.size + o; if (f.pos < 0) f.pos = 0; dv().setBigUint64(out, BigInt(f.pos), true); return 0; },
      fd_tell: (fd, out) => { const f = fds.get(fd); if (!f) return EBADF; dv().setBigUint64(out, BigInt(f.pos || 0), true); return 0; },
      fd_close: fd => { fds.delete(fd); return 0; },
      fd_renumber: (a, b) => { const f = fds.get(a); if (!f) return EBADF; fds.set(b, f); fds.delete(a); return 0; },
      path_unlink_file: (fd, p, l) => { files.delete(norm(str(p, l))); return 0; },
      path_remove_directory: () => 0,
      path_create_directory: () => 0,
      fd_sync: () => 0, fd_datasync: () => 0, poll_oneoff: () => 0, sched_yield: () => 0,
    };
    const proxy = new Proxy(imp, { get: (t, k) => t[k] || (() => { log && log('wasi stub: ' + String(k)); return 52; }) });
    return { imports: proxy, setMemory: m => { mem = m; } };
  }

  async function createZangband(wasmBytes, packBytes, log) {
    const files = unpack(packBytes);
    const w = makeWasi(files, log);
    const instance = await WebAssembly.instantiate(wasmBytes instanceof WebAssembly.Module ? wasmBytes : await WebAssembly.compile(wasmBytes), { wasi_snapshot_preview1: w.imports });
    const E = instance.exports; w.setMemory(E.memory);
    if (E._initialize) E._initialize();
    const dec = new TextDecoder();
    const out = () => JSON.parse(dec.decode(new Uint8Array(E.memory.buffer, E.zb_buf(), E.zb_len())));
    const zb = {
      init(seed) { const r = E.zb_init(seed >>> 0); if (r) throw new Error('zb_init ' + r); },
      features() { E.zb_features(); return out(); },
      dump() { E.zb_dump(); return out(); },
      move(x, y) { return E.zb_move(x, y); },
      kill(i) { E.zb_kill(i); },
      down(x, y) { return E.zb_down(x, y); },
      up(x, y) { return E.zb_up(x, y); },
      turns(n) { return Number(E.zb_turns(n)); },
      isDay() { return E.zb_is_day(); },
      pick(o) { return E.zb_pick(o); },
      fieldDel(f) { return E.zb_field_del(f); },
      storeOpen(x, y) { return E.zb_store_open(x, y) ? out() : null; },
      storeBuy(o) { return E.zb_store_buy(o) ? out() : null; },
      storeList() { return E.zb_store_list() ? out() : null; },
      fall(x, y) { return E.zb_fall(x, y); },
      recall(x, y) { return E.zb_recall(x, y); },
      summon(x, y) { return E.zb_summon(x, y); },
    };
    return zb;
  }
  root.createZangband = createZangband;
})(typeof window !== 'undefined' ? window : globalThis);
