// 文档资产自检:检查 README 引用的图片/链接是否存在、标题层级是否跳级
// 用法:node tools/check-readme.js
const fs = require('fs');
const path = require('path');
process.chdir(path.resolve(__dirname, '..'));

const t = fs.readFileSync('README.md', 'utf8');

// 排除围栏代码块内的内容(代码里的 # 注释不算标题)
let inFence = false;
const lines = t.split(/\r?\n/).filter(l => {
  if (/^\s*```/.test(l)) { inFence = !inFence; return false; }
  return !inFence;
});

const imgs = [...t.matchAll(/<img src="([^"]+)"/g)].map(m => m[1]);
let bad = 0;
for (const i of imgs) {
  const ok = fs.existsSync(i);
  if (!ok) bad++;
  console.log(ok ? 'OK  ' : 'MISS', 'img', i);
}

for (const m of t.matchAll(/!?\[[^\]]*\]\(([^)\s]+)\)/g)) {
  const p = m[1].split('#')[0];
  if (/^https?:/.test(p) || !p) continue;
  const ok = fs.existsSync(p);
  if (!ok) bad++;
  console.log(ok ? 'OK  ' : 'MISS', 'link', p);
}

console.log('--- headings ---');
let prev = 0;
for (const l of lines) {
  const m = /^(#{1,6})\s+(.*)$/.exec(l);
  if (!m) continue;
  const lvl = m[1].length;
  if (prev && lvl > prev + 1) { console.log('JUMP  h' + prev + ' -> h' + lvl, m[2]); bad++; }
  prev = lvl;
  console.log('#'.repeat(lvl), m[2]);
}
console.log(bad === 0 ? '\nALL OK' : `\n${bad} problem(s)`);
process.exit(bad === 0 ? 0 : 1);
