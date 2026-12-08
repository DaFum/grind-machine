// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// BE04 SINE FOLDER (INSERT TYPE 9) in the editor: the dynamic firmware descriptors, separate Native0 / Native1 data,
// protocol, user presets, project backup / restore, and compatibility. node, no browser, no hardware.
//   node web/editor/test_insert_sine.mjs          (also run by node web/test_web.mjs)
import { pathToFileURL } from "node:url";
import * as P from "./proto.mjs";
import { createMockDevice, loadDeviceData } from "./mock_device.mjs";
import { connect } from "./session.mjs";
import { ProjectsModel } from "./tab_projects.mjs";
import { PresetsModel } from "./tab_presets.mjs";

const { CMD, SCOPE, RC, LAYOUT } = P;
const FAST = { timeout: 40, longTimeout: 120, tries: 3, silence: 60, backoff: 25, backoffMax: 100, giveUp: 100000, keepAlive: 100000 };
const LEGACY = ["OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR"]; // the legacy names, as the firmware shows them

export async function runSineTests(log = console.log) {
  let passed = 0, failed = 0;
  const ok = (c, what) => { if (c) passed++; else { failed++; log(`FAIL sine: ${what}`); } };
  const d0 = await loadDeviceData(), d1 = await loadDeviceData({ native: true });
  const idx = (d) => Object.fromEntries(d.P.map((n, i) => [n, i]));
  const I0 = idx(d0), I1 = idx(d1);

  /* the data files: Native1 gets a 10th type, Native0 is untouched, every old id is kept */
  const tp0 = d0.tp[I0.ITYPE], tp1 = d1.tp[I1.ITYPE];
  ok(tp0.max === 8 && tp1.max === 9, "data: TYPE max 8 (Native0) / 9 (Native1)");
  ok(JSON.stringify(d0.P) === JSON.stringify(d1.P), "data: the parameter ids are identical in both");
  ok(d0.insRow === undefined || d0.insRow === null || !d0.insRow.some?.((x) => x === 9), "data: Native0 has no SINE row");
  ok(JSON.stringify(d1.tp.map((t, i) => (i === I1.ITYPE || i === I1.IA || i === I1.IB || i === I1.IC ? 0 : t)))
    === JSON.stringify(d0.tp.map((t, i) => (i === I0.ITYPE || i === I0.IA || i === I0.IB || i === I0.IC ? 0 : t))), "data: every other track descriptor is identical");

  const open = async (data, o) => {
    const m = createMockDevice(data, { grind: true, ...o }), r = await connect(m.access, { timing: FAST });
    if (!r.ok) throw new Error(r.message);
    return { m, s: r.session };
  };
  const names = async (s, id) => {
    const a = { scope: SCOPE.TRACK, track: P.NONE, id }, r = await s.request(CMD.DESC, { ...a, first: 0 }), n = [...r.items];
    while (n.length < r.nnames) { const x = await s.request(CMD.DESC, { ...a, first: n.length }); if (!x.items.length) break; n.push(...x.items); }
    return { min: r.min, max: r.max, def: r.def, names: n, label: r.label };
  };

  const n1 = await open(d1, {}), n0 = await open(d0, {});
  try {
    /* protocol: DESC of TYPE and of A / B / C follow the firmware */
    const t1 = await names(n1.s, LAYOUT.uprFx[17]), t0 = await names(n0.s, LAYOUT.uprFx[17]);
    ok(t1.names.join() === [...LEGACY, "SINE"].join() && t1.max === 9, "DESC TYPE (Native1): 0..8 as before, 9 = SINE");
    ok(t0.names.join() === LEGACY.join() && t0.max === 8, "DESC TYPE (Native0): 0..8 only");
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.ITYPE, value: 9 });
    const sel = await n1.s.request(CMD.SELECT, { track: 2 }).catch(() => null);
    const dd = [];
    for (const k of ["IA", "IB", "IC"]) {
      const r = await n1.s.request(CMD.DESC, { scope: SCOPE.TRACK, track: 2, id: I1[k], first: 0 });
      dd.push(r);
    }
    ok(dd.map((r) => r.label).join() === "FOLD,SYMM,BIAS" && dd.every((r) => r.min === 0 && r.max === 127 && r.def === 64),
      `DESC A/B/C with TYPE 9: FOLD SYMM BIAS, 0..127, default 64 (${dd.map((r) => r.label)})`);
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.ITYPE, value: 1 });
    const dr = await n1.s.request(CMD.DESC, { scope: SCOPE.TRACK, track: 2, id: I1.IA, first: 0 });
    ok(dr.label !== "FOLD", "DESC A with TYPE 1: the legacy row again, not FOLD");

    /* SET / GET round trip, clamping */
    const set = async (dev, v) => dev.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.ITYPE, value: v });
    await set(n1, 9);
    const g = await n1.s.request(CMD.GET, { scope: SCOPE.TRACK, track: 2, id: I1.ITYPE, count: 1 });
    ok(g.values[0].value === 9 && n1.m.tracks[2].p[I1.ITYPE] === 9, "SET TYPE 9 -> GET 9 (Native1)");
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.IA, value: 127 });
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.IB, value: 0 });
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.IC, value: 127 });
    ok([I1.IA, I1.IB, I1.IC].map((i) => n1.m.tracks[2].p[i]).join() === "127,0,127", "FOLD / SYMM / BIAS extremes stored");
    /* out of range: the SET must succeed and clamp (not be rejected): start below the maximum so a rejection shows */
    await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.IA, value: 100 });
    const rA = await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1.IA, value: 200 });
    ok(rA.rc === 0 && n1.m.tracks[2].p[I1.IA] === 127, "FOLD above its range: the SET succeeds and clamps to exactly 127");
    await set(n1, 5);
    const rT = await set(n1, 40);
    ok(rT.rc === 0 && n1.m.tracks[2].p[I1.ITYPE] === 9, "TYPE above 9: the SET succeeds and clamps to exactly 9 (Native1)");
    await set(n0, 4);
    const rT0 = await set(n0, 9);
    ok(rT0.rc === 0 && n0.m.tracks[2].p[I0.ITYPE] === 8, "TYPE 9 on a Native0 device: the SET succeeds and clamps to exactly 8 (CHOR)");

    /* legacy types keep their ids and their parameter rows */
    for (let t = 0; t <= 8; t++) {
      await set(n1, t); await set(n0, t);
      ok(n1.m.tracks[2].p[I1.ITYPE] === t && n0.m.tracks[2].p[I0.ITYPE] === t, `legacy TYPE ${t} unchanged`);
      for (const k of ["IA", "IB", "IC"]) {
        const a = await n1.s.request(CMD.DESC, { scope: SCOPE.TRACK, track: 2, id: I1[k], first: 0 });
        const b = await n0.s.request(CMD.DESC, { scope: SCOPE.TRACK, track: 2, id: I0[k], first: 0 });
        ok(a.label === b.label && a.min === b.min && a.max === b.max && a.def === b.def, `legacy TYPE ${t} ${k}: Native0 and Native1 rows equal`);
      }
    }

    /* user presets: FX TYPE 9 stored, kept through the record, loaded onto a track */
    await set(n1, 9);
    for (const [k, v] of [["IA", 100], ["IB", 20], ["IC", 7]]) await n1.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I1[k], value: v });
    const pm = new PresetsModel(n1.s, { storage: null });
    await pm.load();
    const slot = pm.slots.findIndex((x) => !x) >= 0 ? pm.slots.findIndex((x) => !x) : 0;
    const sv = await pm.saveTrack(slot, 2), k17 = 17;
    ok(sv.fx[k17] === 9 && sv.fx[k17 + 1] === 100 && sv.fx[k17 + 2] === 20 && sv.fx[k17 + 3] === 7 && !sv.voiceOnly, "preset: TYPE 9 and its A/B/C saved from the track");
    const rec = pm.record(), back = P.decodePresets(rec);
    ok(back.slots[slot].fx[k17] === 9 && P.encodePresets(back.slots, back.moved).every((b, i) => b === rec[i]), "preset: the UPR2 record round trips byte for byte");
    await pm.write();
    ok(n1.m.upr[slot] && n1.m.upr[slot].fx[k17] === 9, "preset: written to a Native1 device with TYPE 9");
    await set(n1, 0);
    await n1.s.request(CMD.PRESET_LOAD, { track: 2, id: d1.presets.length + slot });
    ok(n1.m.tracks[2].p[I1.ITYPE] === 9 && n1.m.tracks[2].p[I1.IA] === 100 && n1.m.tracks[2].p[I1.IC] === 7, "preset: loaded onto a track, TYPE 9 and A/B/C applied");
    /* the same record on a Native0 device: stored clamped to its last type (the editor does not lie) */
    const pm0 = new PresetsModel(n0.s, { storage: null });
    await pm0.load();
    pm0.slots[slot] = JSON.parse(JSON.stringify(pm.slots[slot]));
    await pm0.write();
    ok(n0.m.upr[slot] && n0.m.upr[slot].fx[k17] === 8, "preset: TYPE 9 written to a Native0 device is clamped to 8");

    /* project backup / restore: known live values, saved; then all five changed; a restore of the loaded slot reloads it at once
     * (mock_device.mjs: as the firmware loads the loaded slot again), and the live values are read back with GET */
    const live = async (dev, I) => {
      const out = [];
      for (const id of [I.ITYPE, I.IA, I.IB, I.IC, I.IMIX]) out.push((await dev.s.request(CMD.GET, { scope: SCOPE.TRACK, track: 2, id, count: 1 })).values[0].value);
      return out.join();
    };
    const put = async (dev, I, v) => {
      for (const [k, x] of [["ITYPE", v[0]], ["IA", v[1]], ["IB", v[2]], ["IC", v[3]], ["IMIX", v[4]]]) {
        const r = await dev.s.request(CMD.SET, { scope: SCOPE.TRACK, track: 2, id: I[k], value: x });
        if (r.rc) throw new Error(`SET ${k}=${x}: rc ${r.rc}`);
      }
    };
    const pj = new ProjectsModel(n1.s), WANT = [100, 20, 7, 55];
    await put(n1, I1, [9, ...WANT]);
    ok(n1.m.loaded === 0, "restore: slot A is the loaded slot (a restore of it reloads the live state at once)");
    await n1.s.request(CMD.SAVE, { slot: 0 });
    const bk = await pj.backupProject(0);
    const file = JSON.parse(JSON.stringify(bk.file)), rd = P.readProjectFile(file), proj = P.decodeProject(rd.record);
    ok(proj.ok && proj.tracks[2].p[I1.ITYPE] === 9 && proj.tracks[2].p[I1.IA] === 100 && proj.tracks[2].p[I1.IB] === 20
      && proj.tracks[2].p[I1.IC] === 7 && proj.tracks[2].p[I1.IMIX] === 55, "backup: the project record holds TYPE 9, A/B/C and MIX");
    ok(P.encodeProject(proj).every((b, i) => b === rd.record[i]), "backup: the record re-encodes byte for byte");
    await put(n1, I1, [3, 11, 99, 100, 9]);
    ok(await live(n1, I1) === "3,11,99,100,9", "restore: all five live insert values changed before the restore");
    await pj.restoreProjectFile(file, 0);
    ok(await live(n1, I1) === `9,${WANT.join()}`, `restore (Native1): live TYPE 9 and A/B/C/MIX back as saved (${await live(n1, I1)})`);
    const pr = P.decodeProject(n1.m.objBytes(1));
    ok(pr.ok && pr.tracks[2].p[I1.ITYPE] === 9, "restore (Native1): TYPE 9 in the slot's bytes too");
    /* a restore into an inactive slot keeps its stored record: clean, not "unsaved" (the clamp is at load) */
    await pj.restoreProjectFile(file, 2);
    const st1 = n1.m.state(), l1 = n1.m.request(CMD.BACKUP_LIST).objects[3];
    ok(!(st1.dirty & 4) && !(l1.flags & P.BF.UNSAVED) && P.decodeProject(n1.m.objBytes(3)).tracks[2].p[I1.ITYPE] === 9, "restore into slot C (Native1): clean, TYPE 9 kept");
    const c1 = await n1.s.request(CMD.CUE, { kind: P.CUE.SLOT, n: 2 });
    ok(c1.rc === 0 && n1.m.state().slot === 2 && await live(n1, I1) === `9,${WANT.join()}`, `CUE into slot C (Native1): the switch succeeded, live TYPE 9 and A/B/C/MIX (${await live(n1, I1)})`);
    /* the same file onto a Native0 device: the same four raw knob values, TYPE clamped to exactly 8 */
    await put(n0, I0, [0, 1, 2, 3, 4]);
    ok(n0.m.loaded === 0 && await live(n0, I0) === "0,1,2,3,4", "restore: the Native0 device's live values changed before the restore");
    const pj0 = new ProjectsModel(n0.s);
    await pj0.restoreProjectFile(file, 0);
    ok(await live(n0, I0) === `8,${WANT.join()}`, `restore (Native0): live TYPE exactly 8 and the same four raw values (${await live(n0, I0)})`);
    const fl0 = () => n0.m.request(CMD.BACKUP_LIST).objects;
    ok(!(fl0()[1].flags & P.BF.UNSAVED) && !(n0.m.state().dirty & 1), "restore into the loaded slot (Native0): the normalised load is clean, not unsaved");
    await put(n0, I0, [7, WANT[0], WANT[1], WANT[2], WANT[3]]);
    ok(!!(fl0()[1].flags & P.BF.UNSAVED), "restore into the loaded slot (Native0): a later live TYPE edit marks it unsaved");
    await pj0.restoreProjectFile(file, 0);
    await pj0.restoreProjectFile(file, 2);
    const st0 = n0.m.state(), l0 = n0.m.request(CMD.BACKUP_LIST).objects[3];
    ok(!(st0.dirty & 4) && !(l0.flags & P.BF.UNSAVED) && P.decodeProject(n0.m.objBytes(3)).tracks[2].p[I0.ITYPE] === 9, "restore into slot C (Native0): clean, the stored record keeps TYPE 9, no unsaved flag");
    const c0 = await n0.s.request(CMD.CUE, { kind: P.CUE.SLOT, n: 2 });
    ok(c0.rc === 0 && n0.m.state().slot === 2 && await live(n0, I0) === `8,${WANT.join()}`, `CUE into slot C (Native0): the switch succeeded, live TYPE exactly 8 and the same four raw values (${await live(n0, I0)})`);
    ok(P.decodeProject(n0.m.objBytes(3)).tracks[2].p[I0.ITYPE] === 9, "CUE into slot C (Native0): the stored record still holds TYPE 9");
    ok(!(fl0()[3].flags & P.BF.UNSAVED) && !(n0.m.state().dirty & 4), "CUE into slot C (Native0): the normalised load is clean, not unsaved");
    await put(n0, I0, [7, WANT[0], WANT[1], WANT[2], WANT[3]]);
    ok(!!(fl0()[3].flags & P.BF.UNSAVED), "CUE into slot C (Native0): a later live TYPE edit marks it unsaved");
  } finally { n1.s.close?.(); n0.s.close?.(); }
  return { passed, failed };
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const r = await runSineTests();
  console.log(`insert sine: ${r.passed} passed, ${r.failed} failed`);
  process.exit(r.failed ? 1 : 0);
}
