// docs/Writing Equations.md and docs/Functions.md -> pages of the equation editor: node tools/make_guide.mjs in.md out.html
// Only the Markdown that guide uses. A line "<!--web: ...-->" replaces the paragraph after it on the page.
// web/guide.js adds the Play buttons; without it, each example is still a link to the editor.
import { readFileSync, writeFileSync } from 'node:fs';

const md = readFileSync(process.argv[2], 'utf8');
const esc = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const SITE = 'https://soggybag.github.io/Bytebeat/';
const inline = (s) => s.split(/(`[^`]+`)/).map((part) => (part[0] === '`' && part.length > 1 ? `<code>${esc(part.slice(1, -1))}</code>`
  : esc(part).replace(/\*\*(.+?)\*\*/g, '<strong>$1</strong>')
    .replace(/\[([^\]]+)\]\(([^)]+)\)/g, (_, text, url) => `<a href="${url.replace(SITE, './')}">${text}</a>`))).join('');
const slug = (s) => s.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');

const about = process.argv[2].includes('Functions')
  ? { line: 'Everything you can call in an equation, with examples to play.', other: ['guide.html', 'Guide'],
    description: 'Every function of the Bytebeat equation editor: what it does, what it takes, and an example to play.' }
  : { line: 'How the maths changes the sound.', other: ['functions.html', 'Functions'],
    description: 'How each piece of maths changes the sound of a bytebeat equation, with examples to play.' };
const lines = md.split('\n'), out = [], contents = [];
let title = '', web = null, i = 0;
const block = (test) => { const got = []; while (i < lines.length && test(lines[i])) got.push(lines[i++]); return got; };
while (i < lines.length) {
  const line = lines[i];
  let m;
  if (!line.trim()) { ++i; continue; }
  if ((m = /^<!--web: (.*)-->$/.exec(line))) { web = m[1]; ++i; continue; }
  if ((m = /^(#+) (.*)$/.exec(line))) {
    ++i;
    if (m[1] === '#') { title = m[2]; continue; }
    const id = slug(m[2]);
    if (m[1] === '##') contents.push(`<li><a href="#${id}">${inline(m[2])}</a></li>`);
    out.push(`<h${m[1].length} id="${id}">${inline(m[2])}</h${m[1].length}>`);
  } else if (line.startsWith('```')) {
    ++i;
    const code = block((l) => !l.startsWith('```')).join('\n');
    ++i;
    while (!lines[i].trim()) ++i;
    m = /^\[Hear it: (.+)\]\((.+)\)$/.exec(lines[i++]);
    if (!m) throw new Error(`No "Hear it" link after: ${code}`);
    out.push(`<div class="example" data-name="${esc(m[1])}"><pre><code>${esc(code)}</code></pre><p class="controls"><a href="${m[2].replace(SITE, './')}">Open in the editor</a></p></div>`);
  } else if (line.startsWith('|')) {
    const rows = block((l) => l.startsWith('|')).map((l) => l.replace(/^\||\|$/g, '').split(/(?<!\\)\|/).map((c) => c.trim().replace(/\\\|/g, '|')));
    const row = (r, tag) => `<tr>${r.map((c) => `<${tag}>${inline(c)}</${tag}>`).join('')}</tr>`;
    out.push(`<div class="scroll"><table><thead>${row(rows[0], 'th')}</thead><tbody>${rows.slice(2).map((r) => row(r, 'td')).join('')}</tbody></table></div>`);
  } else if (/^(- |\d+\. )/.test(line)) {
    const tag = line[0] === '-' ? 'ul' : 'ol';
    out.push(`<${tag}>${block((l) => /^(- |\d+\. )/.test(l)).map((l) => `<li>${inline(l.replace(/^(- |\d+\. )/, ''))}</li>`).join('')}</${tag}>`);
  } else {
    const text = block((l) => l.trim() && !/^(#|\||```|- |\d+\. )/.test(l)).join(' ');
    out.push(`<p>${inline(web ?? text)}</p>`);
    web = null;
  }
}

writeFileSync(process.argv[3], `<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>${esc(title)}</title>
<meta name="description" content="${esc(about.description)}">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="stylesheet" href="style.css">
</head>
<body>
<main>
<section class="panel" aria-label="Contents">
  <h1>${esc(title)}</h1>
  <p>${esc(about.line)}</p>
  <p class="links"><a class="button" href="./">Equation editor</a> <a class="button" href="${about.other[0]}">${about.other[1]}</a></p>
  <nav aria-label="On this page"><ul>${contents.join('')}</ul></nav>
</section>
<article class="work guide">
${out.join('\n')}
</article>
</main>
<div id="toast" role="status" hidden></div>
<script type="module" src="guide.js"></script>
</body>
</html>
`);
