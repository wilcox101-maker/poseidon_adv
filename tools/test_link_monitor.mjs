#!/usr/bin/env node
// Host test for docs/monitor/index.html: extracts the generated PROTO table and
// the pure PARSER block, then replays fixture lines through them.
// Run: node tools/test_link_monitor.mjs   (Node 18+, no dependencies)
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import vm from 'node:vm';
import assert from 'node:assert/strict';

const root = fileURLToPath(new URL('..', import.meta.url));
const html = readFileSync(root + 'docs/monitor/index.html', 'utf8');
const cut = (a, b) => { const i = html.indexOf(a), j = html.indexOf(b); assert.ok(i >= 0 && j > i, 'markers ' + a); return html.slice(i, j); };
const code = cut('/* BEGIN GENERATED PROTOCOL', '/* END GENERATED PROTOCOL */') + '\n' +
             cut('// BEGIN PARSER', '// END PARSER') +
             '\n;globalThis.out = {PROTO, identify, classify, Engine, Masker, splitHostStamp, typeInfo};';
const ctx = {};
vm.createContext(ctx);
vm.runInContext(code, ctx);
const {PROTO, identify, classify, Engine, Masker, splitHostStamp, typeInfo} = ctx.out;

let n = 0;
const t = (name, fn) => { fn(); n++; console.log('ok', name); };

t('protocol table', () => {
  assert.equal(PROTO.version, 5);
  assert.equal(typeInfo(1).name, 'YOHOHO');
  assert.equal(typeInfo(60).name, 'RESP_WIFI_DET');
  assert.equal(typeInfo(17).name, 'CMD_HS_CAPTURE');
  assert.equal(typeInfo(99).known, false);
});

t('identify banners', () => {
  assert.equal(identify('[POSEIDON] v0.9.3-6dece61 (Dec  5 2026) boot').role, 'hub');
  assert.equal(identify('POSEIDON GODZILLA node — P3: radar').role, 'godzilla');
  assert.equal(identify("  HELLO 'GODZILLA28' role=2 every 5000 ms").name, 'GODZILLA28');
  assert.equal(identify("I (512) c5_node: POSEIDON C5 Node 'C5-1A2B' online").name, 'C5-1A2B');
  assert.equal(identify("I (512) c5_node: POSEIDON C5 Node 'POD-1A2B' online").name, 'POD-1A2B');
  assert.equal(identify("I (512) c5_node: POSEIDON C5 Node 'NODE-1A2B' online").name, 'NODE-1A2B');
  assert.equal(identify("I (512) c5_node: POSEIDON C5 Node 'BUOY-1A2B' online").name, 'BUOY-1A2B');
  const gz = identify("  Yo-Ho-Ho 'NODE-5980' role=2 every 5000 ms");
  assert.equal(gz.role, 'godzilla'); assert.equal(gz.name, 'NODE-5980');
  assert.equal(identify('I (9000) c5_node: hello #4 ch=1').role, 'trident');
  assert.equal(identify('I (9000) c5_node: yo-ho-ho #4 ch=1').role, 'trident');
  assert.equal(identify('[link] t=12s yo-ho-ho ok | sends ok=3 fail=0 | ch=1 | heap_int=40000 min=30000 blk=20000').role, 'godzilla');
  assert.equal(identify('[link] t=12s hello ok | sends ok=3 fail=0 | ch=1 | heap_int=40000 min=30000 blk=20000').role, 'godzilla');
  assert.equal(identify('  board: ES3C28P').variant, 'ES3C28P');
  assert.equal(identify('random text'), null);
});

t('classify C5 lines', () => {
  let e = classify('I (10000) c5_node: yo-ho-ho #5 ch=1');
  assert.equal(e.cat, 'yohoho'); assert.equal(e.yohoho.n, 5); assert.equal(e.sum, 'Yo-Ho-Ho #5 ch1');
  e = classify('I (10000) c5_node: hello #4 ch=1');
  assert.equal(e.cat, 'yohoho'); assert.equal(e.yohoho.n, 4); assert.equal(e.devMs, 10000); assert.ok(!e.issue);
  e = classify('I (10000) c5_node: hello #6 ch=6');
  assert.equal(e.sev, 'warn'); assert.ok(e.issue);
  e = classify('I (20000) c5_node: cmd type=11 seq=7 from 24:6f:...');
  assert.equal(e.dir, 'rx'); assert.equal(e.type, 11); assert.equal(e.seq, 7); assert.equal(e.sum, 'RX CMD_SCAN_5G seq 7');
  e = classify('I (20000) c5_node: cmd type=99 seq=7 from 24:6f:...');
  assert.equal(e.sev, 'err');
  e = classify('W (20000) c5_node: unknown CMD type=27 seq=3');
  assert.equal(e.sev, 'err'); assert.match(e.notes[0], /no handler/);
  e = classify('\x1b[0;33mW (21000) c5_node: dup seq=7, drop\x1b[0m'.replace(/\x1b\[[0-9;]*m/g, ''));
  assert.equal(e.sev, 'warn'); assert.equal(e.sum, 'DROPPED');
  e = classify('W (1) node_host_eth: link down');
  assert.equal(e.cat, 'eth'); assert.ok(e.issue);
});

t('classify Godzilla diag lines', () => {
  let e = classify('[link] t=36s yo-ho-ho ok | sends ok=12 fail=0 | ch=1 | heap_int=41000 min=30000 blk=20000');
  assert.equal(e.cat, 'yohoho'); assert.equal(e.devMs, 36000);
  e = classify('[link] t=35s hello ok | sends ok=12 fail=0 | ch=1 | heap_int=41000 min=30000 blk=20000');
  assert.equal(e.cat, 'yohoho'); assert.equal(e.devMs, 35000); assert.ok(!e.issue);
  e = classify('[link] send FAIL ESP_ERR_ESPNOW_NO_MEM (0x3067) type=60 scan_ch=6 streak=1 heap_int=9000');
  assert.equal(e.sev, 'err'); assert.ok(e.tags.includes('NO_MEM')); assert.equal(e.sum, 'SEND FAIL RESP_WIFI_DET');
  e = classify('[link] t=40s hello FAIL | sends ok=12 fail=3 | ch=6 | heap_int=9000 min=5000 blk=4000');
  assert.equal(e.sev, 'err'); assert.ok(e.notes.length >= 3);
  e = classify('[alert] t=41s raise AirTag ble rssi=-60 heap_int=30000');
  assert.equal(e.cat, 'alert');
});

t('classify hub + crash lines', () => {
  let e = classify('[c5-tx] type=10 seq=5 peers=1 started=1 mode=1 ch=1');
  assert.equal(e.dir, 'tx'); assert.equal(e.type, 10); assert.ok(!e.issue);
  e = classify('[c5-tx] type=10 seq=5 peers=0 started=1 mode=1 ch=1');
  assert.ok(e.issue);
  e = classify('[c5-tx] unicast peer0 rc=12391 (ESP_ERR_ESPNOW_NO_MEM)');
  assert.equal(e.sev, 'err'); assert.ok(e.tags.includes('NO_MEM'));
  e = classify("Guru Meditation Error: Core  1 panic'ed (LoadProhibited). Exception was unhandled.");
  assert.equal(e.cat, 'crash');
  e = classify('rst:0xc (RTC_SW_CPU_RST),boot:0x8 (SPI_FAST_FLASH_BOOT)');
  assert.equal(e.sev, 'warn');
  e = classify('rst:0x1 (POWERON),boot:0x8 (SPI_FAST_FLASH_BOOT)');
  assert.ok(!e.issue);
});

t('engine: TX matched to RX across devices', () => {
  const g = new Engine();
  g.addSource(1, {}); g.addSource(2, {});
  g.ingest(1, '[POSEIDON] v0.9.3 (x) boot', 1000);
  g.ingest(2, "I (500) c5_node: POSEIDON C5 Node 'C5-1A2B' online", 1001);
  const tx = g.ingest(1, '[c5-tx] type=11 seq=9 peers=1 started=1 mode=1 ch=1', 2000);
  const rx = g.ingest(2, 'I (1500) c5_node: cmd type=11 seq=9 from 24:6f:...', 2012);
  assert.equal(rx.link, tx.id); assert.equal(tx.link, rx.id);
  assert.match(rx.notes.join(), /12 ms/);
  assert.equal(g.sources.get(1).label, 'Hub'); assert.equal(g.sources.get(2).label, 'Trident C5-1A2B');
  assert.equal(g.tick(9000).length, 0);
});

t('engine: unanswered TX and missing Yo-Ho-Ho', () => {
  const g = new Engine();
  g.addSource(1, {}); g.addSource(2, {});
  g.ingest(1, '[POSEIDON] v0.9.3 (x) boot', 0);
  g.ingest(2, 'I (100) c5_node: hello #0 ch=1', 0);
  g.ingest(1, '[c5-tx] type=10 seq=1 peers=1 started=1 mode=1 ch=1', 1000);
  const r1 = g.tick(4500);
  assert.equal(r1.length, 1); assert.equal(r1[0].sum, 'NO RX');
  const r2 = g.tick(30000);
  assert.equal(r2.length, 1); assert.equal(r2[0].sum, 'Yo-Ho-Ho MISSING');
  assert.equal(g.tick(31000).length, 0, 'flagged once');
  const h = g.ingest(2, 'I (40000) c5_node: hello #2 ch=1', 40000);
  assert.ok(!h.notes.some(x => /gap/.test(x)), 'gap already reported by tick');
  assert.equal(g.issues.length, 2);
});

t('engine: offline gap, reboot and send-fail deltas', () => {
  const g = new Engine();
  g.addSource(1, {offline: true});
  g.ingest(1, '[link] t=5s hello ok | sends ok=1 fail=0 | ch=1 | heap_int=41000 min=30000 blk=20000', 1);
  const late = g.ingest(1, '[link] t=30s hello ok | sends ok=2 fail=2 | ch=1 | heap_int=41000 min=30000 blk=20000', 2);
  assert.ok(late.notes.some(x => /gap 25\.0 s/.test(x)));
  assert.ok(late.notes.some(x => /2 ESP-NOW send/.test(x)));
  const c = new Engine(); c.addSource(1, {offline: true});
  c.ingest(1, 'I (50000) c5_node: hello #10 ch=1', 1);
  const rb = c.ingest(1, 'I (9000) c5_node: hello #0 ch=1', 2);
  assert.ok(rb.notes.some(x => /rebooted/.test(x)));
});

t('engine: C5 learns the Godzilla MAC prefix from a 60/61 batch', () => {
  const g = new Engine();
  g.addSource(1, {}); g.addSource(2, {});
  g.ingest(1, 'POSEIDON GODZILLA node — P3', 0);
  g.ingest(1, "  HELLO 'GODZILLA28' role=2 every 5000 ms", 1);
  g.ingest(2, 'I (100) c5_node: cmd type=61 seq=3 from 7c:df:...', 2);
  const h = g.ingest(2, 'I (200) c5_node: cmd type=1 seq=4 from 7c:df:...', 3);
  assert.ok(h.notes.includes('from GODZILLA28'));
  assert.equal(h.cat, 'yohoho'); assert.equal(h.dir, 'rx');
});

t('hub feed: [nx] lines', () => {
  let e = classify('[nx] rx t=5000 type=1 seq=0 len=30 rssi=-41 from=7c:df:a1:00:11:22');
  assert.equal(e.dir, 'rx'); assert.ok(e.hubFeed); assert.equal(e.type, 1); assert.equal(e.devMs, 5000);
  assert.equal(identify('[nx] rx t=1 type=1 seq=0 len=30 rssi=-41 from=7c:df:a1:00:11:22').role, 'hub');
  e = classify('[nx] drop t=6000 reason=version v=4 len=240 from=24:6f:28:aa:1a:2b');
  assert.equal(e.sev, 'err'); assert.match(e.notes[0], /v4/);
  e = classify('[nx] drop t=6000 reason=magic v=0 len=20 from=24:6f:28:aa:1a:2b');
  assert.ok(!e.issue);
  e = classify('[nx] lost=3');
  assert.equal(e.sev, 'warn');
});

t('hub feed: node silence, Godzilla learning, reply matching', () => {
  const g = new Engine();
  g.addSource(1, {}); g.addSource(2, {});
  g.ingest(1, '[POSEIDON] v0.9.3 (x) boot', 0);
  g.ingest(2, 'POSEIDON GODZILLA node — P3', 0);
  g.ingest(1, '[nx] rx t=100 type=61 seq=9 len=300 rssi=-50 from=7c:df:a1:00:11:22', 100);
  const y = g.ingest(1, '[nx] rx t=200 type=1 seq=0 len=30 rssi=-50 from=7c:df:a1:00:11:22', 200);
  assert.ok(y.notes.some(n => n === 'from Godzilla'));
  const late = g.ingest(1, '[nx] rx t=20000 type=1 seq=0 len=30 rssi=-50 from=7c:df:a1:00:11:22', 20000);
  assert.ok(late.issue && late.notes.some(n => /no Yo-Ho-Ho from this node/.test(n)));
  assert.equal(g.tick(25000).length, 0);
  const r = g.tick(33000);
  assert.equal(r.length, 1); assert.equal(r[0].sum, 'NODE SILENT');
  const tx = g.ingest(1, '[c5-tx] type=10 seq=44 peers=1 started=1 mode=1 ch=1', 40000);
  const rp = g.ingest(1, '[nx] rx t=40010 type=40 seq=44 len=10 rssi=-45 from=24:6f:28:aa:1a:2b', 40015);
  assert.equal(rp.link, tx.id);
  assert.ok(rp.notes.some(n => /reply to CMD_PING seq 44, 15 ms/.test(n)));
  assert.ok(tx.notes.some(n => /answered with RESP_PONG/.test(n)));
});

t('masking', () => {
  const m = new Masker();
  const a = m.mask('BSSID: 24:6F:28:AA:BB:CC ch 6 SSID: HomeNet-5G');
  assert.equal(a, 'BSSID: MAC-1 ch 6 SSID: SSID-1');
  assert.equal(m.mask('again 24:6f:28:aa:bb:cc'), 'again MAC-1');
  assert.equal(m.mask("[wifi_connect] ssid='My Wifi' pass_len=8"), "[wifi_connect] ssid=SSID-2 pass_len=8");
  assert.equal(m.mask('[c5] HS captured bssid=246F28AABBCC sta=112233445566 m2=121'), '[c5] HS captured bssid=MAC-1 sta=MAC-2 m2=121');
  assert.equal(m.mask('I (1) c5_node: cmd type=10 seq=1 from 24:6f:...'), 'I (1) c5_node: cmd type=10 seq=1 from MACP-1:…');
  assert.equal(m.mask('got IP 192.168.1.40'), 'got IP IP-1');
  assert.equal(m.mask("karma: cloning 'Cafe Free' on ch 6"), "karma: cloning 'SSID-3' on ch 6");
  assert.equal(m.mask('Trident C5-1A2B'), 'Trident NODE-1');
  assert.equal(m.mask("Yo-Ho-Ho 'POD-5980' role=2"), "Yo-Ho-Ho 'NODE-2' role=2");
  assert.equal(m.mask('again POD-5980'), 'again NODE-2');
  assert.equal(m.mask("Yo-Ho-Ho 'NODE-77AB' role=2"), "Yo-Ho-Ho 'NODE-3' role=2");
  assert.equal(m.mask("C5 Node 'BUOY-0C1D' online"), "C5 Node 'NODE-4' online");
  assert.equal(m.mask('SSIDs: 12'), 'SSIDs: 12');
});

t('host time stamps in saved logs', () => {
  assert.deepEqual({...splitHostStamp('12:34:56.789 -> hello')}, {ms: 45296789, rest: 'hello'});
  assert.equal(splitHostStamp('[01:02:03.4] x').ms, 3723400);
  assert.equal(splitHostStamp('I (1) c5_node: x'), null);
});

console.log(`\n${n} test groups passed`);
