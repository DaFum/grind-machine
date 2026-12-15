// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The pointer gestures both simulator pages share (web/sim/controls.js bindPointerGestures): node tests/sim_pointer.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { HeldSet, bindPointerGestures, LATCH_MS, B } from '../web/sim/controls.js';

// ---- the pointer gestures both pages share (SIM01/R05), on a fake device and fake timers
function gestureRig() {
  const handlers = {}, held = new HeldSet(), log = [], timers = new Map();
  let t = 0, nextTimer = 1;
  const device = { addEventListener: (type, f) => { (handlers[type] ??= []).push(f); } };
  const captures = new Set();
  const mkEl = ctl => ({ dataset: { ctl }, classList: { contains: c => c === 'btn' && ctl.startsWith('btn:') }, setPointerCapture: id => captures.add(id) });
  const toggleLatch = ctl => { if (held.holds(ctl, 'latch')) { held.release(ctl, 'latch'); log.push(`unlatch ${ctl}`); } else { held.press(ctl, 'latch'); log.push(`latch ${ctl}`); } };
  const gestures = bindPointerGestures(device, {
    press: (ctl, src) => { held.press(ctl, src); log.push(`press ${ctl} ${src}`); },
    release: (ctl, src) => { held.release(ctl, src); log.push(`release ${ctl} ${src}`); },
    toggleLatch,
    unlatch: ctl => { held.release(ctl, 'latch'); log.push(`unlatch ${ctl}`); },
    isLatched: ctl => held.holds(ctl, 'latch'),
    isHeld: (ctl, src) => held.holds(ctl, src),
    autoLatch: ctl => ctl !== `btn:${B.HOME}`,
    timers: { set: (f, ms) => { const id = nextTimer++; timers.set(id, { f, at: t + ms }); return id; }, clear: id => timers.delete(id) },
  });
  const fire = (type, e) => { for (const f of handlers[type] ?? []) f(e); };
  return {
    held, log, gestures, timers,
    down: (id, ctl, pointerType = 'touch') => fire('pointerdown', { target: { closest: () => mkEl(ctl) }, pointerId: id, pointerType, button: 0, preventDefault() {} }),
    end: (type, id) => fire(type, { pointerId: id }),
    advance: ms => { t += ms; for (const [id, x] of [...timers]) if (x.at <= t) { timers.delete(id); x.f(); } },
  };
}
test('pointer gestures: ending a HOME touch (up, cancel, capture loss) releases it; HOME is never auto-latched', () => {
  for (const end of ['pointerup', 'pointercancel', 'lostpointercapture']) {
    const r = gestureRig();
    r.down(1, `btn:${B.HOME}`);
    r.advance(LATCH_MS * 2);
    assert.ok(r.held.holds(`btn:${B.HOME}`, 'p1'), 'held while the finger stays');
    assert.ok(!r.held.holds(`btn:${B.HOME}`, 'latch'), 'HOME is not latched by the timer');
    r.end(end, 1);
    assert.ok(!r.held.holds(`btn:${B.HOME}`, 'p1'), `${end} lets HOME go`);
    assert.equal(r.timers.size, 0);
  }
});
test('pointer gestures: a button held 600 ms by touch latches (FX); an ended gesture cannot latch later', () => {
  let r = gestureRig();
  r.down(1, 'btn:0');
  r.advance(LATCH_MS - 1);
  assert.ok(!r.held.holds('btn:0', 'latch'));
  r.advance(1);
  assert.ok(r.held.holds('btn:0', 'latch'), 'latched after 600 ms');
  for (const end of ['pointerup', 'pointercancel', 'lostpointercapture']) {
    r = gestureRig();
    r.down(7, 'btn:0');
    r.advance(LATCH_MS - 100);
    r.end(end, 7);
    r.advance(LATCH_MS * 3);
    assert.ok(!r.held.holds('btn:0', 'latch'), `${end} before the timer: nothing latches afterwards`);
    assert.ok(!r.held.holds('btn:0', 'p7'));
  }
});
test('pointer gestures: a reused pointer id does not inherit the old gesture\'s timer; a mouse never auto-latches', () => {
  const r = gestureRig();
  r.down(3, 'btn:0');
  r.advance(LATCH_MS - 50);
  r.down(3, 'btn:1');                              // the same id again without an end
  assert.ok(!r.held.holds('btn:0', 'p3'), 'the old press is over');
  r.advance(60);
  assert.ok(!r.held.holds('btn:0', 'latch') && !r.held.holds('btn:1', 'latch'), 'the old timer did not fire into the new gesture');
  r.advance(LATCH_MS);
  assert.ok(r.held.holds('btn:1', 'latch'), 'the new gesture has its own timer');
  const m = gestureRig();
  m.down(9, 'btn:0', 'mouse');
  m.advance(LATCH_MS * 3);
  assert.ok(!m.held.holds('btn:0', 'latch'));
});
test('pointer gestures: two pointers are independent; cancelAll drops the pending timers', () => {
  const r = gestureRig();
  r.down(1, 'btn:0');
  r.down(2, 'btn:2');
  r.end('pointerup', 1);
  assert.ok(!r.held.holds('btn:0', 'p1') && r.held.holds('btn:2', 'p2'));
  r.gestures.cancelAll();
  r.advance(LATCH_MS * 2);
  assert.ok(!r.held.holds('btn:2', 'latch'), 'a reset or blur leaves no timer behind');
});
test('pointer gestures: a latched button is let go by a tap', () => {
  const r = gestureRig();
  r.down(1, 'btn:0');
  r.advance(LATCH_MS);
  r.end('pointerup', 1);
  assert.ok(r.held.holds('btn:0', 'latch'));
  r.down(2, 'btn:0');
  assert.ok(!r.held.holds('btn:0', 'latch'), 'the tap lets it go');
});

