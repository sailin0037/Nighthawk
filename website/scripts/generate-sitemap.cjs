const fs = require('fs');
const path = require('path');

const today = new Date().toISOString().split('T')[0];
const baseUrl = 'https://www.nighthawkpdfreader.app';

// Only final canonical HTTP-200 URLs appear in sitemap.xml
const canonicalPages = [
  { path: '/', changefreq: 'weekly', priority: '1.0' },
  { path: '/download', changefreq: 'weekly', priority: '0.9' },
  { path: '/release-1-5', changefreq: 'monthly', priority: '0.9' },
  { path: '/benchmarks', changefreq: 'monthly', priority: '0.9' },
  { path: '/nighthawk-tools-and-shortcuts', changefreq: 'monthly', priority: '0.9' },
  { path: '/dark-mode', changefreq: 'monthly', priority: '0.8' },
  { path: '/annotations', changefreq: 'monthly', priority: '0.8' },
  { path: '/security', changefreq: 'monthly', priority: '0.9' },
  { path: '/privacy', changefreq: 'monthly', priority: '0.7' },
  { path: '/adobe-acrobat-alternative', changefreq: 'monthly', priority: '0.8' },
  { path: '/foxit-reader-alternative', changefreq: 'monthly', priority: '0.8' },
  { path: '/microsoft-edge-pdf-reader-alternative', changefreq: 'monthly', priority: '0.8' },
  { path: '/okular-and-pdfgear-alternative', changefreq: 'monthly', priority: '0.8' },
  { path: '/sumatra-pdf-alternative-with-dark-mode', changefreq: 'monthly', priority: '0.8' },
  { path: '/how-to-fix-pdf-scrolling-lag', changefreq: 'monthly', priority: '0.8' },
  { path: '/how-to-set-default-pdf-reader-windows-11', changefreq: 'monthly', priority: '0.8' },
  { path: '/pdf-reader-for-research-papers-and-students', changefreq: 'monthly', priority: '0.8' },
  { path: '/pdf-dark-mode-without-inverting-images', changefreq: 'monthly', priority: '0.8' },
  { path: '/pdf-reader-for-low-end-pc', changefreq: 'monthly', priority: '0.8' },
  { path: '/large-pdf-viewer', changefreq: 'monthly', priority: '0.8' },
  { path: '/portable-pdf-reader-windows', changefreq: 'monthly', priority: '0.8' },
  { path: '/linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/download-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/sumatrapdf-for-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/windows-to-linux-pdf-reader', changefreq: 'monthly', priority: '0.8' },
  { path: '/okular-alternative-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/pdf-dark-mode-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/linux-pdf-reader-appimage', changefreq: 'monthly', priority: '0.8' },
  { path: '/change-default-pdf-reader-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/annotate-pdf-linux', changefreq: 'monthly', priority: '0.8' },
  { path: '/search-scanned-pdf-linux', changefreq: 'monthly', priority: '0.8' }
];

let xml = `<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">
`;

for (const page of canonicalPages) {
  xml += `  <url>
    <loc>${baseUrl}${page.path}</loc>
    <lastmod>${today}</lastmod>
    <changefreq>${page.changefreq}</changefreq>
    <priority>${page.priority}</priority>
  </url>
`;
}

xml += `</urlset>
`;

const publicPath = path.join(__dirname, '..', 'public', 'sitemap.xml');
const rootPath = path.join(__dirname, '..', 'sitemap.xml');

fs.writeFileSync(publicPath, xml);
fs.writeFileSync(rootPath, xml);

console.log(`Sitemap generated with ${canonicalPages.length} canonical URLs.`);
