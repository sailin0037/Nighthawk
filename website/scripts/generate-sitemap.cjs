const fs = require('node:fs');
const path = require('node:path');

const root = path.join(__dirname, '..');
const origin = 'https://www.nighthawkpdfreader.app';
const pages = fs.readdirSync(root).filter(file => file.endsWith('.html') && file !== '404.html').sort();
const canonicalUrls = pages.map(file => {
  const html = fs.readFileSync(path.join(root, file), 'utf8');
  const expected = origin + (file === 'index.html' ? '/' : `/${path.basename(file, '.html')}`);
  const canonical = html.match(/<link rel="canonical" href="([^"]+)"/)?.[1];

  if (canonical !== expected) {
    throw new Error(`Expected canonical URL ${expected} in ${file}, found ${canonical}`);
  }

  return canonical;
});

canonicalUrls.sort();
const xml = [
  '<?xml version="1.0" encoding="UTF-8"?>',
  '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">',
  ...canonicalUrls.map(url => `  <url><loc>${url}</loc></url>`),
  '</urlset>',
  '',
].join('\n');

fs.writeFileSync(path.join(root, 'public', 'sitemap.xml'), xml);
console.log(`Generated sitemap with ${canonicalUrls.length} canonical URLs.`);
