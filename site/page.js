const WIDE = { ' ': 2.4, I: 0, '.': 0, ':': 0, ',': 0, '!': 0, '1': 2, '(': 2, ')': 2, '-': 3 };
const REPO = 'https://github.com/adromero/ommatidion';

function draw(words) {
  let x = 0, d = '';
  for (const c of words.toUpperCase()) {
    for (const line of (LETTERS[c] || '').split(';').filter(Boolean)) {
      const p = line.split(' ').map(s => [+s[0], +s[1]]);
      const at = ([a, b]) => `${(x + a * .78).toFixed(2)} ${b}`;
      d += 'M' + at(p[0]);
      for (let i = 1; i < p.length; i++) {
        const [a, b] = p[i - 1], [e, f] = p[i];
        if (Math.abs(e - a) === 1 && Math.abs(f - b) === 1) {
          const flat = i > 1 ? p[i - 2][1] === b : !p[i + 1] || p[i + 1][0] === e;
          d += 'Q' + at(flat ? [e, b] : [a, f]) + ' ' + at(p[i]);
        } else d += 'L' + at(p[i]);
      }
    }
    x += (WIDE[c] ?? 4) * .78 + 1.75;
  }
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', `-.4 -.4 ${(x - .95).toFixed(2)} 6.8`);
  svg.setAttribute('role', 'img');
  svg.setAttribute('aria-label', words);
  const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
  path.setAttribute('d', d);
  svg.append(path);
  return svg;
}

function el(tag, props, ...kids) {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...kids);
  return e;
}

for (const h of document.querySelectorAll('[data-draw]')) h.replaceChildren(draw(h.dataset.draw));

const cards = APPS.map(a => {
  const drawable = [...a.name.toUpperCase()].every(c => c === ' ' || LETTERS[c]);
  const card = el('li', {},
    el('img', { src: `pics/${a.id}.png`, alt: `${a.name} on the watch`, width: 410, height: 502, loading: 'lazy' }),
    el('h3', { className: a.color }, drawable ? draw(a.name) : a.name),
    el('p', {}, a.about),
    el('p', { className: 'by' }, 'By ', el('a', { href: `https://github.com/${a.author}` }, a.author), ' · ',
      el('a', { href: `${REPO}/blob/main/apps/${a.id}.lua`, ariaLabel: `${a.name} code` }, 'Code'), ' · ',
      el('a', { href: `${REPO}/issues/new?title=${encodeURIComponent('Problem with ' + a.name)}`, ariaLabel: `Report a problem with ${a.name}` }, 'Report')));
  return { a, card, words: `${a.name} ${a.about} ${a.author} ${a.kind}`.toLowerCase() };
});
document.getElementById('apps').append(...cards.map(c => c.card));

let kind = 'all';
const find = document.getElementById('find');
const kinds = ['all', ...['tools', 'money', 'fitness', 'games', 'travel', 'radio', 'other'].filter(k => APPS.some(a => a.kind === k))];
const buttons = kinds.map(k => el('button', { type: 'button', onclick: () => { kind = k; show(); } }, k[0].toUpperCase() + k.slice(1)));
document.getElementById('kinds').append(...buttons);

function show() {
  const want = find.value.toLowerCase().split(/\s+/).filter(Boolean);
  let n = 0;
  for (const c of cards) {
    const on = (kind === 'all' || c.a.kind === kind) && want.every(w => c.words.includes(w));
    c.card.hidden = !on;
    n += on;
  }
  buttons.forEach((b, i) => b.setAttribute('aria-pressed', kinds[i] === kind));
  document.getElementById('none').hidden = n > 0;
}
find.oninput = show;
show();
