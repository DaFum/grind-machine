// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The playbook's text: the data's three inline marks (**bold**, `code`, [text](https://link)) and nothing else. No DOM,
// so node tests it (tests/sim_playbook.mjs). Everything is escaped first, so a string can never add markup of its own.
const ESC = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
export const esc = s => String(s).replace(/[&<>"']/g, c => ESC[c]);
const marks = s => s.replace(/`([^`]+)`/g, '<code>$1</code>').replace(/\*\*([^*]+)\*\*/g, '<b>$1</b>');
export const rich = s => {
  const links = [];                                  // a link's destination is opaque: no mark touches it
  const held = esc(s).replace(/\[([^\]]+)\]\((https:\/\/[^)\s]+)\)/g, (m, text, href) => {
    links.push([text, href]);
    return `\u0000${links.length - 1}\u0000`;
  });
  return marks(held)
    .replace(/\u0000(\d+)\u0000/g, (m, n) => {
      const [text, href] = links[Number(n)];
      return `<a href="${href}" target="_blank" rel="noopener">${marks(text)}</a>`;
    })
    .replace(/\n/g, '<br>');
};
