// Runs the dashboard's own update() code with no values, then with some, and checks that nothing blinks.
// node firmware/tests/test_dashboard.js
const fs = require('fs'), path = require('path'), assert = require('assert');
const html = fs.readFileSync(path.join(__dirname, '../../app/dashboard.html'), 'utf8');
const grab = re => { const m = html.match(re); assert(m, String(re)); return m[0]; };
const code = [/^const fresh = .*$/m, /^const hiOf = .*$/m, /^const loOf = .*$/m, /^function update\(\) \{[\s\S]*?^\}/m].map(grab).join('\n');
const sig = JSON.parse(fs.readFileSync(path.join(__dirname, '../../app/signals.json'), 'utf8')).signals.filter(s => !s.unavailable);
function classList() {  // same rule as the browser: an undefined second argument means "flip"
  const c = new Set();
  return {c, toggle(n, f) { const on = f === undefined ? !c.has(n) : !!f; on ? c.add(n) : c.delete(n); }};
}
const VAL = {}, cells = sig.map(s => ({w: {s: s.id, t: 'number'}, s, el: {classList: classList()}, vl: {}}));
const update = new Function('VAL', 'cells', `const why=null,ws=null,mode='sim',$=()=>({dataset:{}}),unitOf=()=>'',fmt=(s,v)=>String(v),rangeOf=()=>[0,1],frac=()=>0,esc=x=>x;${code};return update`)(VAL, cells);
const look = () => cells.map(c => [...c.el.classList.c].sort().join());
for (let i = 0; i < 5; i++) { update(); assert(look().every(x => x === 'stale'), 'a tile without a value changes look'); }
for (const s of sig) VAL[s.id] = {t: Date.now(), v: s.kind === 'num' ? (s.warn_hi ?? 0) : s.kind === 'bool' ? true : 'N'};
for (let i = 0; i < 5; i++) { update(); assert.deepStrictEqual(look(), sig.map(s => s.kind === 'bool' ? 'on' : s.warn_hi != null ? 'hot' : '')); }
console.log(`${cells.length} tiles steady with and without values`);
