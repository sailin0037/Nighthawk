const REDIRECTS = {
  "/trust": "/security",
  "/performance": "/benchmarks",
  "/performance.html": "/benchmarks",
  "/fastest-pdf-reader": "/benchmarks",
  "/fastest-pdf-reader.html": "/benchmarks",
  "/fastest-pdf-reader-for-low-end-pc": "/pdf-reader-for-low-end-pc",
  "/fastest-pdf-reader-for-low-end-pc.html": "/pdf-reader-for-low-end-pc",
  "/why-does-adobe-acrobat-use-so-much-ram": "/benchmarks",
  "/why-does-adobe-acrobat-use-so-much-ram.html": "/benchmarks",
  "/windows-10-pdf-reader": "/download",
  "/windows-10-pdf-reader.html": "/download",
  "/windows-11-pdf-reader": "/download",
  "/windows-11-pdf-reader.html": "/download",
  "/best-free-pdf-reader": "/",
  "/best-free-pdf-reader.html": "/",
  "/best-open-source-pdf-tools": "/",
  "/best-open-source-pdf-tools.html": "/",
  "/pdf-reader-without-ads-or-popups": "/",
  "/pdf-reader-without-ads-or-popups.html": "/",
  "/pdf-reader-with-biological-dark-mode": "/dark-mode",
  "/pdf-reader-with-biological-dark-mode.html": "/dark-mode",
  "/science-of-dark-mode-reading": "/dark-mode",
  "/science-of-dark-mode-reading.html": "/dark-mode",
  "/offline-pdf-reader": "/privacy",
  "/offline-pdf-reader.html": "/privacy",
  "/offline-pdf-reader-local-first": "/privacy",
  "/offline-pdf-reader-local-first.html": "/privacy",
  "/is-it-safe-to-upload-pdfs": "/privacy",
  "/is-it-safe-to-upload-pdfs.html": "/privacy",
  "/pdf-reader-with-biometric-vault": "/security",
  "/pdf-reader-with-biometric-vault.html": "/security",
  "/adobe-acrobat-free-alternative-no-subscription": "/adobe-acrobat-alternative",
  "/adobe-acrobat-free-alternative-no-subscription.html": "/adobe-acrobat-alternative",
  "/foxit-reader-free-alternative": "/foxit-reader-alternative",
  "/foxit-reader-free-alternative.html": "/foxit-reader-alternative",
  "/how-to-fix-pdf-rendering-lag": "/how-to-fix-pdf-scrolling-lag",
  "/how-to-fix-pdf-rendering-lag.html": "/how-to-fix-pdf-scrolling-lag"
};

export async function onRequest(context) {
  const { request, next, env } = context;
  const url = new URL(request.url);
  const acceptHeader = request.headers.get("accept") || "";

  // 0. Enforce canonical HTTPS + www host in a single 301 hop
  if (url.hostname === "nighthawkpdfreader.app" || url.protocol === "http:") {
    const canonicalUrl = new URL(request.url);
    canonicalUrl.protocol = "https:";
    canonicalUrl.hostname = "www.nighthawkpdfreader.app";
    if (REDIRECTS[canonicalUrl.pathname]) {
      canonicalUrl.pathname = REDIRECTS[canonicalUrl.pathname];
    } else if (canonicalUrl.pathname === "/index.html") {
      canonicalUrl.pathname = "/";
    } else if (canonicalUrl.pathname.endsWith(".html")) {
      canonicalUrl.pathname = canonicalUrl.pathname.slice(0, -5);
    }
    return Response.redirect(canonicalUrl.toString(), 301);
  }

  // 0b. 301 redirect retired doorway URLs and .html extensions
  if (REDIRECTS[url.pathname]) {
    return Response.redirect(`https://www.nighthawkpdfreader.app${REDIRECTS[url.pathname]}${url.search}`, 301);
  }
  if (url.pathname === "/index.html") {
    return Response.redirect(`https://www.nighthawkpdfreader.app/${url.search}`, 301);
  }
  if (url.pathname.endsWith(".html") && url.pathname !== "/404.html") {
    return Response.redirect(`https://www.nighthawkpdfreader.app${url.pathname.slice(0, -5)}${url.search}`, 301);
  }

  // 1. Robots.txt: Clean AEO and search engine directives
  if (url.pathname === "/robots.txt") {
    const robotsTxt = `User-agent: *
Allow: /

# Answer Engine Optimization (AEO)
# Explicitly allow AI crawlers so Nighthawk PDF Reader is cited in search and AI overviews
User-agent: GPTBot
Allow: /

User-agent: ChatGPT-User
Allow: /

User-agent: ClaudeBot
Allow: /

User-agent: PerplexityBot
Allow: /

User-agent: Google-Extended
Allow: /

User-agent: Applebot-Extended
Allow: /

User-agent: Bytespider
Allow: /

User-agent: CCBot
Allow: /

User-agent: anthropic-ai
Allow: /

User-agent: FacebookBot
Allow: /

User-agent: Amazonbot
Allow: /

Allow: /llms.txt
Allow: /index.md
Allow: /auth.md

Sitemap: https://www.nighthawkpdfreader.app/sitemap.xml
`;
    return new Response(robotsTxt, {
      status: 200,
      headers: {
        "Content-Type": "text/plain; charset=utf-8",
        "Cache-Control": "public, max-age=3600",
        "Access-Control-Allow-Origin": "*"
      }
    });
  }

  // 2. Markdown content negotiation
  if (acceptHeader.toLowerCase().includes("text/markdown")) {
    let mdPath = "/index.md";
    if (url.pathname === "/auth" || url.pathname === "/auth.md") {
      mdPath = "/auth.md";
    } else if (url.pathname.endsWith(".md")) {
      mdPath = url.pathname;
    }

    try {
      const mdUrl = new URL(mdPath, request.url);
      const assetRes = await env.ASSETS.fetch(mdUrl);
      if (assetRes && assetRes.ok) {
        const markdown = await assetRes.text();
        const tokens = Math.round(markdown.length / 4);
        return new Response(markdown, {
          status: 200,
          headers: {
            "Content-Type": "text/markdown; charset=utf-8",
            "x-markdown-tokens": String(tokens),
            "Access-Control-Allow-Origin": "*",
            "Vary": "Accept"
          }
        });
      }
    } catch (err) {
      // Proceed if asset fetch fails
    }
  }

  // 3. Try default asset handling
  const response = await next();

  // 4. Handle missing routes cleanly (prevent soft 404)
  if (response.status === 404) {
    try {
      const notFoundUrl = new URL("/404.html", request.url);
      const notFoundRes = await env.ASSETS.fetch(notFoundUrl);
      if (notFoundRes && notFoundRes.ok) {
        return new Response(notFoundRes.body, {
          status: 404,
          headers: {
            "Content-Type": "text/html; charset=utf-8"
          }
        });
      }
    } catch (e) {
      // Fallback
    }
  }

  return response;
}
