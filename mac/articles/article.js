// Turns the page that is open in the built-in browser into plain text for the Pala.
// Runs after Readability.js. Returns {state, title, text, words, whole}:
// state "ok", "locked" (only the beginning is readable: the login is missing) or "none" (no article).
function palaArticle() {
  const clean = s => (s || '').replace(/\u00ad|\u200b/g, '').replace(/[\s\u00a0]+/g, ' ').trim();
  const nodes = [];
  for (const s of document.querySelectorAll('script[type="application/ld+json"]')) {
    try {
      const walk = o => { if (Array.isArray(o)) o.forEach(walk); else if (o && typeof o === 'object') { nodes.push(o); if (o['@graph']) walk(o['@graph']); } };
      walk(JSON.parse(s.textContent));
    } catch (e) {}
  }
  const ld = nodes.find(o => /Article|BlogPosting|Review/.test([].concat(o['@type']).join())) || {};
  const copy = document.cloneNode(true);
  copy.querySelectorAll('figure,aside,nav,form,button,audio,video,iframe,[aria-hidden="true"]').forEach(e => e.remove());
  const found = new Readability(copy, { charThreshold: 200 }).parse();
  if (!found) return { state: 'none', title: '', text: '', words: 0, whole: null };
  const box = document.createElement('template');
  box.innerHTML = found.content;
  const blocks = [];
  const walk = el => {
    for (const e of el.children) {
      if (/^(P|H[1-6]|LI|BLOCKQUOTE|PRE)$/.test(e.tagName) && !e.querySelector('p,li')) {
        const t = clean(e.textContent);
        if (t && t !== blocks[blocks.length - 1] && !/^(anzeige|werbung|advertisement|ad)$/i.test(t)) blocks.push(e.tagName === 'LI' ? '– ' + t : t);
      } else if (e.children.length) walk(e);
      else {
        const t = clean(e.textContent);          // text that stands in a bare div
        if (t.length > 80) blocks.push(t);
      }
    }
  };
  walk(box.content);
  const h1 = document.querySelectorAll('h1');
  const title = clean(ld.headline) || (h1.length === 1 && clean(h1[0].textContent)) || clean(found.title);
  if (blocks[0] === title) blocks.shift();
  const body = blocks.join('\n\n');
  const words = body ? body.split(/\s+/).length : 0;
  const paid = nodes.some(o => /^false$/i.test(String(o.isAccessibleForFree)));
  const wanted = Number(ld.wordCount) || 0;
  const locked = (wanted > 0 && words < wanted * 0.6) || (paid && words < 250);
  const author = clean(found.byline), site = clean(found.siteName) || location.hostname.replace(/^www\./, '');
  // Articles on several pages have one address with all of it (ZEIT)
  const whole = [...document.querySelectorAll('a[href]')].map(a => a.href.split(/[?#]/)[0])
    .find(h => h === location.href.split(/[?#]/)[0].replace(/\/(seite-\d+)?$/, '') + '/komplettansicht');
  return { whole: whole || null, state: words < 40 && !locked ? 'none' : locked ? 'locked' : 'ok', title, words,
           text: [title, [author, site].filter(Boolean).join(', '), body].filter(Boolean).join('\n\n') + '\n' };
}
