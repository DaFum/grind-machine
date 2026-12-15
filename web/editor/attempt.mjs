// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// One Connect click, owned by one revocable attempt. The editor is one per browser (instance.mjs): when another tab takes it,
// or this page is hidden, an attempt that has not published its session yet must stop at once: no further MIDI request, no
// session handed to the page, no message or button change. Each attempt carries an AbortSignal that session.connect honours
// (its provisional session is closed on cancellation); the page asks attempts.active(a) after every await. No DOM here:
// web/editor/test_page.mjs drives it.
export class Attempts {
  #cur = null;
  /** a new attempt; the one before it, if any, is revoked */
  begin() {
    this.revoke();
    const ctl = new AbortController();
    this.#cur = { ctl, signal: ctl.signal };
    return this.#cur;
  }
  /** still the current attempt and not revoked */
  active(a) { return this.#cur === a && !a.signal.aborted; }
  /** the editor was taken or the page hidden: the current attempt is over */
  revoke() {
    const a = this.#cur;
    this.#cur = null;
    a?.ctl.abort();
  }
  /** the attempt finished by itself */
  end(a) { if (this.#cur === a) this.#cur = null; }
  /** no attempt is current (finished, or revoked and not replaced) */
  get idle() { return this.#cur === null; }
}

/** The page is hidden or going into the back-forward cache: everything it started ends and the editor is let go. A pending attempt
 * is revoked, an established session is closed (so a restored page cannot go on talking to the FM-1 after another tab took the
 * editor), and only then is the ownership released. getSession(): the page's established session or null. */
export function hidePage({ attempts, single, getSession }) {
  attempts.revoke();
  getSession()?.close("hidden");
  single.cancel();                                       // a claim or "Use here" still pending must not land on a hidden page
  single.release();
}

/** One Connect click: claim the editor, find the FM-1, hand the session to ui.started. ui: { taken(), start(opts), busy(on),
 * say(r | null), started(session) }. Only the current attempt may touch ui after its first await. */
export async function attemptConnect({ attempts, single, getAccess, connect, opts = {}, ui }) {
  const a = attempts.begin();                            // the attempt exists before the first await: hiding the page during the claim revokes it
  if (!single.held) {
    const got = await single.claim();
    if (!attempts.active(a)) {                           // revoked while the claim was pending
      if (got && attempts.idle) single.release();        // a claim this attempt made late is not kept (a newer attempt keeps its own)
      return;
    }
    if (!got) { attempts.end(a); ui.taken(); return; }
  }
  ui.busy(true);
  ui.start(opts);
  try {
    const access = await getAccess();
    if (!attempts.active(a)) return;                     // revoked while the permission prompt was open: its answer is discarded
    const r = await connect(access, { all: !!opts.all, signal: a.signal });
    if (!attempts.active(a)) { r.session?.close(); return; }   // revoked: nothing of this attempt reaches the page
    if (!r.ok) { ui.say(r); return; }
    if (!single.held) { r.session.close(); ui.say(null); return; }   // another tab took the editor meanwhile
    ui.say(null);
    ui.started(r.session);
  } catch (e) {
    if (attempts.active(a)) ui.say(e.why ? e : { message: e.message, links: [] });
  } finally {
    if (attempts.active(a)) { attempts.end(a); ui.busy(false); }
  }
}
