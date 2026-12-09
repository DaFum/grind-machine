// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// BRUTAL EVOLUTION session transfer, the page's side (BE_GET 32 / BE_SET 33, capability BE 0x400, protocol minor 6; MOVE: BE_MOVE 0x800, minor 7;
// firmware/src/editor_be.c, firmware/src/grind/be_session.c). No DOM here: node tests drive it against the mock.
//
// The device keeps a session token {epoch, revision}: it moves when an exported byte really changes (a knob, a step, a lock,
// a recipe, a morph, KEEP) and the epoch when the context is replaced (a project load, a cue's pattern, INIT ALL). Every read
// and every import step names the token the page read first, so what arrives is one state or "stale", never a mix:
//   export: STATUS -> the BEV1 record in pieces -> the base sections in pieces -> END (still current?) -> save
//   import: STATUS -> (matched base: read the device's base, it must be the one the file was made against) -> BEGIN ->
//           DATA pieces -> COMMIT (all or nothing, one revision) -> read the record back: it must equal what was sent
// BEV1 (576 bytes, little-endian): header 16 { "BEV1", version 1, tracks 8, flags u16 0, length u16 576, MOVE u8 (0..200, 100
// neutral; a firmware without CAP.BE_MOVE takes 100 only), reserved 0, CRC-32 u32 over the record with these four bytes read as zero }, 8 recipes x 20, 8 x 2 endpoints x 20,
// 8 x { POS, ON }, KEEP 64 bytes (8 tracks x 64 steps, one bit each, dormant bits too). The device validates again: it
// is the authority; this check only keeps a broken file from being sent.
import { BE, CAP, CMD, DETAIL, RC, crc32 } from "./proto.mjs";
import { DeviceError } from "./link.mjs";

export const BEV1 = { LEN: 576, HEAD: 16, REC: 16, EP: 176, PO: 496, KEEP: 512, TRACKS: 8, MOVE_NEUTRAL: 100, MOVE_MAX: 200 };
const LIMIT = { curve: 6, target: 3, mode: 5, amount: 100, spanMax: 64, brutal: 127, locks: 7, flags: 1, pos: 100 };

/** why the transfer is not offered (BE.BUSY) */
export const BUSY_TEXT = {
  [BE.BUSY.CHAIN]: "A song chain is running on the FM-1: stop it first.",
  [BE.BUSY.RESTORE]: "A restore is writing to the FM-1: wait for it to finish.",
  [BE.BUSY.UPLOAD]: "A sample upload is under way on the FM-1: wait for it to finish.",
  [BE.BUSY.OTA]: "An update is under way.",
  [BE.BUSY.EXTCLK]: "The FM-1 follows an external clock (its tempo moves with every beat): set CLK to INT.",
  [BE.BUSY.PLAYING]: "The FM-1 is playing: stop it first.",
  [BE.BUSY.GEN]: "A GRIND pattern is waiting or being made: wait for it or cancel it on the FM-1.",
  [BE.BUSY.PREVIEW]: "A preset is being auditioned on the FM-1: leave the list first.",
};

/** code: "stale" (the session changed: read again), "busy" (reason: a BE.BUSY), "unsupported" (the file's MOVE needs CAP.BE_MOVE: nothing sent), "refused" (the device refused the record:
 * detail), "invalid" (the record or a reply is not a valid session), "mismatch" (the device's base is not the file's, or the
 * read-back differs) */
export class BeError extends Error {
  constructor(code, message, extra = {}) { super(message); this.name = "BeError"; this.code = code; Object.assign(this, extra); }
}
const staleError = () => new BeError("stale", "The FM-1's session changed while it was read: read it again.");

const rd32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
const wr32 = (b, o, v) => { b[o] = v & 255; b[o + 1] = (v >>> 8) & 255; b[o + 2] = (v >>> 16) & 255; b[o + 3] = (v >>> 24) & 255; };
const i16 = (b, o) => ((b[o] | b[o + 1] << 8) << 16) >> 16;

/* ---------------------------------------------------------------- the record --- */
export const recipeValid = (r) => r.curve < LIMIT.curve && r.target < LIMIT.target && r.mode < LIMIT.mode && r.amount <= LIMIT.amount
  && r.span >= 1 && r.span <= LIMIT.spanMax && r.brutal <= LIMIT.brutal && (r.locks & ~LIMIT.locks) === 0 && (r.flags & ~LIMIT.flags) === 0;
export function endpointValid(e) {
  if (e.flags !== 1 || e.mode >= LIMIT.mode || e.brutal > LIMIT.brutal) return false;
  if (e.p[0] < -24 || e.p[0] > 24 || e.p[3] < 0 || e.p[3] > 15) return false;
  return e.p.every((v, i) => i === 0 || i === 3 || (v >= 0 && v <= 127));
}
export const morphCompatible = (a, b) => endpointValid(a) && endpointValid(b) && a.model === b.model && a.mode === b.mode && a.p[3] === b.p[3];

/** the session as plain data: { recipes[8] {key[3], curve, amount, span, target, mode, brutal, locks, flags},
 * endpoints[8][2] {p[8], model, mode, brutal, flags} (flags 0 = never captured: all zero), pos[8], on[8], keep[64], move } */
export function neutralSession() {
  return {
    recipes: Array.from({ length: 8 }, () => ({ key: [0, 0, 0], curve: 0, amount: 0, span: 1, target: 0, mode: 0, brutal: 0, locks: 0, flags: 0 })),
    endpoints: Array.from({ length: 8 }, () => [0, 1].map(() => ({ p: Array(8).fill(0), model: 0, mode: 0, brutal: 0, flags: 0 }))),
    pos: Array(8).fill(0), on: Array(8).fill(0), keep: Array(64).fill(0), move: BEV1.MOVE_NEUTRAL,
  };
}
export function encodeSession(s) {
  const o = new Uint8Array(BEV1.LEN);
  o.set([0x42, 0x45, 0x56, 0x31, 1, 8, 0, 0, BEV1.LEN & 255, BEV1.LEN >> 8, s.move, 0]);
  for (let i = 0; i < 8; i++) {
    const r = s.recipes[i], b = BEV1.REC + 20 * i;
    r.key.forEach((k, j) => wr32(o, b + 4 * j, k));
    o.set([r.curve, r.amount, r.span, r.target, r.mode, r.brutal, r.locks, r.flags], b + 12);
    for (let j = 0; j < 2; j++) {
      const e = s.endpoints[i][j], q = BEV1.EP + 40 * i + 20 * j;
      if (!(e.flags & 1)) continue; // (canonical: a never-captured endpoint is all zero)
      e.p.forEach((v, k) => { o[q + 2 * k] = v & 255; o[q + 2 * k + 1] = (v >> 8) & 255; });
      o.set([e.model, e.mode, e.brutal, e.flags], q + 16);
    }
    o[BEV1.PO + 2 * i] = s.pos[i];
    o[BEV1.PO + 2 * i + 1] = s.on[i];
  }
  o.set(s.keep, BEV1.KEEP);
  wr32(o, 12, crc32(o));
  return o;
}
const recordCrc = (b) => { const z = Uint8Array.from(b); wr32(z, 12, 0); return crc32(z); };
/** the session of a record, or a BeError("invalid") naming the first thing wrong (the device checks the same, and more) */
export function decodeSession(b) {
  const bad = (m) => new BeError("invalid", `Not a valid session record: ${m}.`);
  if (!(b instanceof Uint8Array)) b = Uint8Array.from(b);
  if (b.length !== BEV1.LEN) throw bad(`${b.length} bytes, not ${BEV1.LEN}`);
  if (b[0] !== 0x42 || b[1] !== 0x45 || b[2] !== 0x56 || b[3] !== 0x31) throw bad("no BEV1 magic");
  if (b[4] !== 1) throw bad(`version ${b[4]}`);
  if ((b[8] | b[9] << 8) !== BEV1.LEN) throw bad("length field");
  if (rd32(b, 12) !== recordCrc(b)) throw bad("CRC");
  if (b[5] !== 8 || b[6] || b[7] || b[11]) throw bad("header field");
  if (b[10] > BEV1.MOVE_MAX) throw bad(`MOVE ${b[10]} out of range (0..${BEV1.MOVE_MAX})`);
  const s = neutralSession();
  s.move = b[10];
  for (let i = 0; i < 8; i++) {
    const q = BEV1.REC + 20 * i, r = s.recipes[i];
    r.key = [rd32(b, q), rd32(b, q + 4), rd32(b, q + 8)];
    [r.curve, r.amount, r.span, r.target, r.mode, r.brutal, r.locks, r.flags] = b.subarray(q + 12, q + 20);
    if (!recipeValid(r)) throw bad(`recipe ${i + 1}`);
    for (let j = 0; j < 2; j++) {
      const m = BEV1.EP + 40 * i + 20 * j, e = s.endpoints[i][j];
      e.p = Array.from({ length: 8 }, (_, k) => i16(b, m + 2 * k));
      [e.model, e.mode, e.brutal, e.flags] = b.subarray(m + 16, m + 20);
      if (e.flags & 1 ? !endpointValid(e) : b.subarray(m, m + 20).some((x) => x)) throw bad(`morph endpoint ${i + 1}${"AB"[j]}`);
    }
    s.pos[i] = b[BEV1.PO + 2 * i];
    s.on[i] = b[BEV1.PO + 2 * i + 1];
    if (s.pos[i] > LIMIT.pos || s.on[i] > 1) throw bad(`morph position ${i + 1}`);
    if (s.on[i] && !morphCompatible(s.endpoints[i][0], s.endpoints[i][1])) throw bad(`morph ${i + 1} is ON without two compatible endpoints`);
  }
  s.keep = Array.from(b.subarray(BEV1.KEEP, BEV1.KEEP + 64));
  return s;
}

/** a MOVE other than 100 needs CAP.BE_MOVE (minor 7): a T14 firmware (0x400 only) refuses it, so the page does not offer it there */
export const canApplyMove = (session, move) => move === BEV1.MOVE_NEUTRAL || !!(session.info && (session.info.caps & CAP.BE_MOVE));
const moveUnsupported = (move) => new BeError("unsupported", `This file sets MOVE ${move}%, and this FM-1's firmware cannot apply MOVE (protocol minor ${BE.MINOR_NO_MOVE}, no MOVE capability): update the FM-1 to a firmware with protocol minor ${BE.MINOR} first. Nothing was sent.`, { move });
/** the one-line summary of a loaded file the panel shows */
/** the Apply confirmation of a loaded file, from the file itself (never from the status line, which a later read may replace):
 * it names the session-wide MOVE value and its effect on all eight tracks, and says what happens to UNDO */
export function applyConfirmText(f) {
  const move = f.move ?? decodeSession(f.record).move;
  const mv = move === BEV1.MOVE_NEUTRAL ? "MOVE is set to 100% (neutral) on all eight tracks"
    : `MOVE is set to ${move}%, a session-wide value that applies to all eight tracks`;
  const head = f.kind === "record"
    ? "This bare record has no basis: the FM-1's patterns and knobs cannot be checked against it. Replace the recipes, morph endpoints, KEEP and MOVE anyway?"
    : "Replace the recipes, morph endpoints, KEEP and MOVE on the FM-1 with this session?";
  return `${head} ${mv}. A changed session drops UNDO; a session identical to the live one changes nothing.`;
}
export const sessionSummary = (s) => `MOVE ${s.move}% (ALL tracks), ${s.on.filter((x) => x).length} morph${s.on.filter((x) => x).length === 1 ? "" : "s"} ON, ${s.keep.reduce((n, x) => { for (; x; x &= x - 1) n++; return n; }, 0)} KEEP steps`;

/* -------------------------------------------------------------------- the base --- */
/** the canonical base sections the device reads from its tracks (what the record does not carry): GLOBAL u8 schema, u16 count,
 * i16[count]; PARAMS u8 schema, u8 track, u16 count, i16[count]; STEPS u8 schema, u8 track, u16 64, 64 x [flags, cond, note, micro];
 * AUTOMATION u8 schema, u8 PLAY mask, u16 count, count x [key u16, kind, value]. Plain data out */
export function decodeBase(sec, bytes, track) {
  const u16 = (o) => bytes[o] | bytes[o + 1] << 8;
  if (bytes[0] !== BE.SCHEMA) throw new BeError("invalid", "A base section with another schema.");
  if (sec === BE.SEC.GLOBAL) return { values: Array.from({ length: u16(1) }, (_, k) => i16(bytes, 3 + 2 * k)) };
  if (bytes[1] !== (sec === BE.SEC.AUTOMATION ? bytes[1] : track)) throw new BeError("invalid", "A base section of another track.");
  if (sec === BE.SEC.PARAMS) return { track, values: Array.from({ length: u16(2) }, (_, k) => i16(bytes, 4 + 2 * k)) };
  if (sec === BE.SEC.STEPS)
    return { track, steps: Array.from({ length: u16(2) }, (_, k) => ({ flags: bytes[4 + 4 * k], cond: bytes[5 + 4 * k],
      note: (bytes[6 + 4 * k] << 24 >> 24) + 60, micro: bytes[7 + 4 * k] << 24 >> 24 })) };
  return { play: bytes[1], events: Array.from({ length: u16(2) }, (_, k) => ({ key: u16(4 + 4 * k), kind: bytes[6 + 4 * k], value: bytes[7 + 4 * k] << 24 >> 24 })) };
}
/** the base with its fields in one fixed order (arrays keep theirs): equal bases serialize equal, whatever order a file wrote its keys in */
export function canonBase(b) {
  return {
    params: b.params.map((p, t) => ({ track: t, values: p.values.slice() })),
    steps: b.steps.map((x, t) => ({ track: t, steps: x.steps.map((c) => ({ flags: c.flags, cond: c.cond, note: c.note, micro: c.micro })) })),
    global: { values: b.global.values.slice() },
    automation: { play: b.automation.play, events: b.automation.events.map((e) => ({ key: e.key, kind: e.kind, value: e.value })) },
  };
}
export const baseDigest = (base) => JSON.stringify(canonBase(base));

/* ------------------------------------------------------------------ transport --- */
function fail(e) {
  if (!(e instanceof DeviceError)) return e;
  if (e.rc === RC.STALE && e.detail === DETAIL.CHANGED) return staleError();
  if (e.rc === RC.STALE && e.detail === DETAIL.ORDER) return new BeError("stale", "The import was dropped on the FM-1 (it waited too long or was reordered): start again.", { detail: e.detail });
  if (e.rc === RC.BUSY && e.detail > DETAIL.BE_BUSY) {
    const reason = e.detail - DETAIL.BE_BUSY;
    return new BeError("busy", BUSY_TEXT[reason] || "The FM-1 cannot do this now.", { reason });
  }
  if (e.rc === RC.REFUSED) return new BeError("refused", e.detail === DETAIL.CRC ? "The FM-1 found the record damaged (CRC)." :
    e.detail === DETAIL.INVALID ? "The FM-1 refused the record (a field outside its range)." : e.message, { detail: e.detail });
  return e;
}
const get = (session, args) => session.request(CMD.BE_GET, args).catch((e) => { throw fail(e); });
const set = (session, args) => session.request(CMD.BE_SET, args).catch((e) => { throw fail(e); });
const sameToken = (r, t) => r.epoch === t.epoch && r.rev === t.rev;

/** { epoch, rev, schema, len, slot, var, busy, crc } (busy: BE.BUSY; the record's CRC is 0 while busy) */
export async function readStatus(session) {
  const r = await get(session, { op: BE.GET.STATUS });
  if (r.schema !== BE.SCHEMA || r.len !== BEV1.LEN) throw new BeError("invalid", `The FM-1 speaks session schema ${r.schema} (${r.len} bytes): update the editor.`);
  return { epoch: r.epoch, rev: r.rev, schema: r.schema, len: r.len, slot: r.slot, var: r.var, busy: r.busy, crc: r.crc };
}
async function readSlices(session, token, total, one, ident = null) { // total bytes in pieces of at most BE.PIECE, every reply under the token
  const out = new Uint8Array(total);
  for (let off = 0; off < total; off += BE.PIECE) {
    const n = Math.min(BE.PIECE, total - off), r = await one(off, n);
    if (!sameToken(r, token)) throw staleError();
    if (r.offset !== off || r.count !== n || r.data.length !== n || (ident && !ident(r)))
      throw new BeError("invalid", "A piece of another range, section or track than asked.");
    out.set(r.data, off);
  }
  return out;
}
const readMeta = (session, token) => readSlices(session, token, BEV1.LEN,
  (offset, count) => get(session, { op: BE.GET.READ_META, ...token, offset, count }));
const SEC_MAX = { [BE.SEC.GLOBAL]: 512, [BE.SEC.PARAMS]: 512, [BE.SEC.STEPS]: 64, [BE.SEC.AUTOMATION]: 1024 }; // entries a section may declare
async function readSection(session, token, sec, track) {
  const hl = sec === BE.SEC.GLOBAL ? 3 : 4;
  const ident = (r) => r.section === sec && r.track === track;
  const head = await get(session, { op: BE.GET.READ_BASE, ...token, section: sec, track, offset: 0, count: hl });
  if (!sameToken(head, token)) throw staleError();
  if (!ident(head) || head.offset !== 0 || head.count !== hl || head.data.length !== hl)
    throw new BeError("invalid", "A base header of another section or track than asked.");
  const u16 = (o) => head.data[o] | head.data[o + 1] << 8;
  const n = u16(sec === BE.SEC.GLOBAL ? 1 : 2);
  const want = sec === BE.SEC.GLOBAL ? session.info?.gcount : sec === BE.SEC.PARAMS ? session.info?.pcount : undefined;   // the negotiated parameter map
  if (head.data[0] !== BE.SCHEMA || n > SEC_MAX[sec] || (sec === BE.SEC.STEPS && n !== 64) || (want !== undefined && n !== want))
    throw new BeError("invalid", want !== undefined && n !== want ? `A base section of ${n} values where this FM-1 has ${want}: another parameter map.` : "A base section header outside what the FM-1 may send.");
  const total = sec === BE.SEC.GLOBAL ? 3 + 2 * n : sec === BE.SEC.PARAMS ? 4 + 2 * n : 4 + 4 * n;
  const bytes = await readSlices(session, token, total, (offset, count) =>
    get(session, { op: BE.GET.READ_BASE, ...token, section: sec, track, offset, count }), ident);
  if (bytes.length !== total || bytes[0] !== head.data[0] || (bytes[hl - 2] | bytes[hl - 1] << 8) !== n && sec !== BE.SEC.GLOBAL ||
      sec === BE.SEC.GLOBAL && (bytes[1] | bytes[2] << 8) !== n)
    throw new BeError("invalid", "A base section changed its own header while it was read.");
  return decodeBase(sec, bytes, track);
}
/** the base: { global, params[8], steps[8], automation } read under the token */
export async function readBase(session, token) {
  const base = { params: [], steps: [] };
  base.global = await readSection(session, token, BE.SEC.GLOBAL, 0x7f);
  for (let t = 0; t < 8; t++) base.params.push(await readSection(session, token, BE.SEC.PARAMS, t));
  for (let t = 0; t < 8; t++) base.steps.push(await readSection(session, token, BE.SEC.STEPS, t));
  base.automation = await readSection(session, token, BE.SEC.AUTOMATION, 0x7f);
  return base;
}
async function confirmToken(session, token) { // END: nothing moved since the first read
  const r = await get(session, { op: BE.GET.END, ...token });
  if (!sameToken(r, token)) throw staleError();
}
/** Export: STATUS, the record, (the base), END. Resolves { token, status, record (Uint8Array), session, base }; BeError "busy" (the
 * reason: BUSY_TEXT), "stale" (read again: a writer moved the session) or "invalid" (the record does not match its CRC) */
export async function readExport(session, { base = true } = {}) {
  const status = await readStatus(session);
  if (status.busy) throw new BeError("busy", BUSY_TEXT[status.busy] || "The FM-1 cannot export now.", { reason: status.busy });
  const token = { epoch: status.epoch, rev: status.rev };
  const record = await readMeta(session, token);
  if (crc32(record) !== status.crc) throw new BeError("invalid", "The record read does not match the CRC the FM-1 gave.");
  const data = base ? await readBase(session, token) : null;
  await confirmToken(session, token);
  return { token, status, record, session: decodeSession(record), base: data };
}

/** Import: the record (Uint8Array, checked here first) taken over by the FM-1 in one step. opts.expectBase: the base the file
 * was made against (readExport's `base`): the FM-1's current base must equal it (BeError "mismatch", nothing sent).
 * Resolves { changed, token, verified, readBack } once COMMIT is acknowledged (verified: the record read back equals what was sent; readBack "ok" | "differs" | "failed"
 * is how the check went, the import itself stands). Any failure before the COMMIT ack sends ABORT. */
export async function writeImport(session, record, { expectBase = null } = {}) {
  record = Uint8Array.from(record);
  const ses = decodeSession(record);
  if (!canApplyMove(session, ses.move)) throw moveUnsupported(ses.move);   // before STATUS and any BE_SET: never dropped silently
  const status = await readStatus(session);
  if (status.busy) throw new BeError("busy", BUSY_TEXT[status.busy] || "The FM-1 cannot import now.", { reason: status.busy });
  const token = { epoch: status.epoch, rev: status.rev };
  if (expectBase) {
    const now = await readBase(session, token);
    await confirmToken(session, token);
    if (baseDigest(now) !== baseDigest(expectBase))
      throw new BeError("mismatch", "The FM-1's patterns and knobs are not the ones this session was exported with: nothing was changed.");
  }
  await set(session, { op: BE.SET.BEGIN, ...token, total: BEV1.LEN, crc: crc32(record) });
  try {
    for (let offset = 0; offset < BEV1.LEN; offset += BE.PIECE) {
      const count = Math.min(BE.PIECE, BEV1.LEN - offset);
      const r = await set(session, { op: BE.SET.DATA, ...token, offset, count, data: record.subarray(offset, offset + count) });
      if (r.received < offset + count) throw new BeError("invalid", "The FM-1 took fewer bytes than sent.");
    }
    var done = await set(session, { op: BE.SET.COMMIT, ...token });
  } catch (e) {
    if (!(e instanceof BeError) || e.code !== "busy") await session.request(CMD.BE_SET, { op: BE.SET.ABORT }).catch(() => {});
    throw e;
  }
  // COMMIT is acknowledged: the FM-1 holds the session now. A failed read-back is NOT a failed import (and no ABORT follows).
  const next = { epoch: done.epoch, rev: done.rev };
  try {
    const back = await readMeta(session, next);
    const same = back.length === record.length && back.every((x, i) => x === record[i]);
    return { changed: !!done.changed, token: next, verified: same, readBack: same ? "ok" : "differs" };
  } catch (e) {
    return { changed: !!done.changed, token: next, verified: false, readBack: "failed", error: e };
  }
}


/* -------------------------------------------------------------------- the package --- */
/** A session file is either the bare 576-byte BEV1 record (metadata only: no basis, so an import cannot tell which patterns it was
 * made against and needs an explicit confirmation) or this host package: JSON { format, version 1, record (hex), base } where
 * `base` is the decoded canonical basis read in the same export. The package is host-side only; the FM-1 never sees it, the
 * wire layout and the reserved DNA ids are unchanged. */
export const PACKAGE = { FORMAT: "grind-be-session", VERSION: 1 };
/** what a package says about the sample / preset references the sound uses: the FM-1 has no reference inventory to read (REFS: rc 2
 * detail 30), so they are never verified: the file restores the recipes, morphs, KEEP and the patterns / knobs it was exported with,
 * NOT the content of any sample or preset they refer to */
export const REFS_NOTE = "References (samples, presets) are not verified: the sound is restored only as far as those assets are the same on this FM-1.";
const hex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
const unhex = (t) => {
  if (typeof t !== "string" || t.length !== 2 * BEV1.LEN || /[^0-9a-f]/.test(t)) throw new BeError("invalid", "The package's record is not 576 bytes of hex.");
  return Uint8Array.from(t.match(/../g), (h) => parseInt(h, 16));
};
const int = (v, lo, hi) => Number.isInteger(v) && v >= lo && v <= hi;
/** throws BeError "invalid" unless `b` has exactly the shape readBase produces */
export function validateBase(b) {
  const bad = (m) => { throw new BeError("invalid", `The package's basis is damaged: ${m}.`); };
  if (!b || typeof b !== "object") bad("missing");
  if (!Array.isArray(b.global?.values) || b.global.values.length > SEC_MAX[BE.SEC.GLOBAL] || !b.global.values.every((v) => int(v, -32768, 32767))) bad("global");
  if (!Array.isArray(b.params) || b.params.length !== 8 || !Array.isArray(b.steps) || b.steps.length !== 8) bad("tracks");
  for (let t = 0; t < 8; t++) {
    const p = b.params[t], s = b.steps[t];
    if (p?.track !== t || !Array.isArray(p.values) || p.values.length > SEC_MAX[BE.SEC.PARAMS] || !p.values.every((v) => int(v, -32768, 32767))) bad(`params ${t}`);
    if (s?.track !== t || !Array.isArray(s.steps) || s.steps.length !== 64 ||
        !s.steps.every((x) => x && int(x.flags, 0, 255) && int(x.cond, 0, 255) && int(x.note, 0, 255 + 60) && int(x.micro, -128, 127))) bad(`steps ${t}`);
  }
  const a = b.automation;
  if (!a || !int(a.play, 0, 255) || !Array.isArray(a.events) || a.events.length > SEC_MAX[BE.SEC.AUTOMATION] ||
      !a.events.every((e) => e && int(e.key, 0, 65535) && int(e.kind, 0, 255) && int(e.value, -128, 127))) bad("automation");
  return canonBase(b);
}
/** held export -> the bytes of a package file (null when there is no basis to carry) */
export function encodePackage(held) {
  if (!held?.base) return null;
  return new TextEncoder().encode(JSON.stringify({ format: PACKAGE.FORMAT, version: PACKAGE.VERSION, record: hex(held.record), base: held.base,
    counts: { global: held.base.global.values.length, params: held.base.params[0].values.length }, refs: "unverified" }));
}
/** file bytes -> { record, base | null, kind "package" | "record" }; BeError "invalid" for anything else */
export function parseSessionFile(bytes) {
  bytes = Uint8Array.from(bytes);
  if (bytes.length === BEV1.LEN) { decodeSession(bytes); return { record: bytes, base: null, kind: "record" }; }
  let p;
  try { p = JSON.parse(new TextDecoder("utf-8", { fatal: true }).decode(bytes)); }
  catch { throw new BeError("invalid", `Not a session file: a bare ${BEV1.LEN}-byte record or a package was expected.`); }
  if (p?.format !== PACKAGE.FORMAT) throw new BeError("invalid", "Not a GRIND session package.");
  if (p.version !== PACKAGE.VERSION) throw new BeError("invalid", `A session package version ${p.version}: this editor reads ${PACKAGE.VERSION}.`);
  const record = unhex(p.record);
  decodeSession(record);
  const base = validateBase(p.base);
  if (p.counts?.global !== base.global.values.length || p.counts?.params !== base.params[0].values.length || !base.params.every((x) => x.values.length === p.counts.params))
    throw new BeError("invalid", "The package's parameter counts do not match its own basis.");
  return { record, base, kind: "package", counts: p.counts, refs: "unverified" };
}

/* ---------------------------------------------------------------------- model --- */
/** What the tab shows: one state at a time. idle | reading | held (an export is held) | loaded (a file waits for Apply) |
 * applying | done | unverified (applied, read-back not confirmed) | stale | busy | mismatch | error, with `message`. Nothing is
 * written without apply(): a package is applied against its OWN basis; a bare record has none and needs
 * apply({ metadataOnly: true }). The held export is never used as the file's basis. */
export class SessionModel {
  constructor(session) { this.session = session; this.state = "idle"; this.message = ""; this.held = null; this.file = null; this.seq = 0; this.guard = null; }
  /** a transfer is about to start: the tab's clockGuard (playing with SYNC out on: Stop / Continue / Cancel). false: nothing is sent */
  async #go(what) {
    if (this.guard && !(await this.guard())) {
      this.state = this.file ? "loaded" : this.held ? "held" : "idle"; this.message = `Cancelled: ${what} was not started.`;
      return false;
    }
    return true;
  }
  get available() { return this.session.has(CMD.BE_GET) && this.session.has(CMD.BE_SET); }
  #fail(e) {
    if (!(e instanceof BeError)) { this.state = "error"; this.message = e.message || String(e); return false; }
    this.state = e.code === "stale" || e.code === "busy" || e.code === "mismatch" ? e.code : "error";
    this.message = e.message;
    return false;
  }
  /** the live state of the transfer (STATUS) */
  async refresh() {
    try {
      const st = await readStatus(this.session);
      if (st.busy) { this.state = "busy"; this.message = BUSY_TEXT[st.busy] || "Not now."; }
      else if (this.state === "busy" || this.state === "stale") { this.state = this.file ? "loaded" : this.held ? "held" : "idle"; this.message = ""; }
      return st;
    } catch (e) { this.#fail(e); return null; }
  }
  async exportNow() {
    if (!(await this.#go("the read"))) return null;
    this.state = "reading"; this.message = "Reading the session from the FM-1…";
    try {
      this.held = await readExport(this.session);
      this.state = "held"; this.message = "Session read: BEV1 record and base are consistent.";
      return this.held;
    } catch (e) { this.held = null; this.#fail(e); return null; }
  }
  /** the held export as a package file { name, bytes } */
  fileOf() {
    const bytes = encodePackage(this.held);
    return bytes ? { name: "session.grindbe.json", bytes } : null;
  }
  /** the held export's bare record { name, bytes } (metadata only) */
  recordOf() {
    return this.held ? { name: "session.bev1", bytes: this.held.record } : null;
  }
  /** a file chosen by the user: checked against its own contents, then waits for apply(). A failed or superseded load leaves no file. */
  loadFile(bytes) {
    this.file = null;
    try {
      this.file = parseSessionFile(bytes);
      const ses = decodeSession(this.file.record);
      this.file.summary = sessionSummary(ses);
      this.file.move = ses.move;
      this.state = "loaded";
      this.#loadedMessage();
      return true;
    } catch (e) { return this.#fail(e); }
  }
  /** the loaded file's status line, from the capabilities the connected firmware has right now (MOVE support is read again, never kept from load time) */
  #loadedMessage() {
    const f = this.file;
    f.moveOk = canApplyMove(this.session, f.move);
    this.message = (f.kind === "package" ? `Session package read (${f.summary}): press Apply to send it to the FM-1. ${REFS_NOTE}`
      : `Bare record read (${f.summary}, no basis): its patterns and knobs cannot be checked. Apply needs your confirmation. ${REFS_NOTE}`)
      + (f.moveOk ? "" : ` ${moveUnsupported(f.move).message.replace(" Nothing was sent.", " Apply is refused.")}`);
  }
  /** the panel calls this before it draws: a reconnect may have replaced the INFO the file was checked against. The file's eligibility
   * follows the current INFO in every state that keeps the file (loaded, held, done ...); the status line is rewritten only while the
   * file's own message is showing, so a read or apply result is never overwritten. */
  refreshMove() {
    const f = this.file;
    if (!f) return;
    const ok = canApplyMove(this.session, f.move);
    if (ok === f.moveOk) return;
    if (this.state === "loaded") this.#loadedMessage();
    else f.moveOk = ok;
  }
  /** forget the loaded file (a new choice is being read, or the user cleared it) */
  clearFile() { this.file = null; if (this.state === "loaded") { this.state = this.held ? "held" : "idle"; this.message = ""; } }
  /** the explicit Apply of the loaded file: against its own basis (package) or, with metadataOnly, none (bare record) */
  async apply({ metadataOnly = false } = {}) {
    const f = this.file;
    if (!f) { this.state = "error"; this.message = "No session file loaded."; return null; }
    const fm = decodeSession(f.record).move;
    if (!canApplyMove(this.session, fm)) { this.#fail(moveUnsupported(fm)); return null; }   // (a T14 firmware: refused here, no BE_SET)
    if (!f.base && !metadataOnly) { this.state = "error"; this.message = "This file has no basis to check the FM-1's patterns against: confirm to apply the recipes, morphs, KEEP and MOVE only."; return null; }
    const info = this.session.info;
    if (f.counts && info && (info.gcount !== f.counts.global || info.pcount !== f.counts.params)) {
      this.state = "mismatch"; this.message = `This package is of another parameter map (${f.counts.global} globals / ${f.counts.params} knobs; this FM-1 has ${info.gcount} / ${info.pcount}): nothing was changed.`;
      return null;
    }
    if (!(await this.#go("the import"))) return null;
    this.state = "applying"; this.message = "Sending the session to the FM-1…";
    try {
      const r = await writeImport(this.session, f.record, { expectBase: f.base });
      this.held = null;
      if (r.verified) { this.state = "done"; this.message = r.changed ? "Applied and verified on the FM-1." : "The FM-1 already had this session: nothing changed."; }
      else { this.state = "unverified"; this.message = r.readBack === "differs" ? "Applied, but the FM-1 reads back another session: read it again."
        : "Applied (the FM-1 acknowledged it), but the read-back failed: read the session again to check."; }
      return r;
    } catch (e) { this.#fail(e); return null; }
  }
}
