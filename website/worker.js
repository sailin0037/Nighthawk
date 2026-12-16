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

export default {
  async fetch(request, env) {
    const url = new URL(request.url);

    // 1. Canonical host & HTTPS enforcement
    if (url.hostname === "nighthawkpdfreader.app" || url.protocol === "http:") {
      url.protocol = "https:";
      url.hostname = "www.nighthawkpdfreader.app";
      if (REDIRECTS[url.pathname]) {
        url.pathname = REDIRECTS[url.pathname];
      } else if (url.pathname === "/index.html") {
        url.pathname = "/";
      } else if (url.pathname.endsWith(".html")) {
        url.pathname = url.pathname.slice(0, -5);
      }
      return Response.redirect(url.toString(), 301);
    }

    // 2. Retired doorway URLs & .html extension canonicalization
    if (REDIRECTS[url.pathname]) {
      return Response.redirect(`https://www.nighthawkpdfreader.app${REDIRECTS[url.pathname]}${url.search}`, 301);
    }
    if (url.pathname === "/index.html") {
      return Response.redirect(`https://www.nighthawkpdfreader.app/${url.search}`, 301);
    }
    if (url.pathname.endsWith(".html") && url.pathname !== "/404.html") {
      return Response.redirect(`https://www.nighthawkpdfreader.app${url.pathname.slice(0, -5)}${url.search}`, 301);
    }

    // 3. Markdown negotiation for AI crawlers/agents
    const accept = (request.headers.get("accept") || "").toLowerCase();
    if (accept.includes("text/markdown") && (url.pathname === "/" || url.pathname === "/llms.txt" || url.pathname === "/index.md")) {
      const mdAsset = await env.ASSETS.fetch(new URL("/llms.txt", request.url));
      if (mdAsset && mdAsset.ok) {
        return new Response(mdAsset.body, {
          status: 200,
          headers: {
            "Content-Type": "text/markdown; charset=utf-8",
            "Vary": "Accept",
            "Access-Control-Allow-Origin": "*"
          }
        });
      }
    }

    return env.ASSETS.fetch(request);
  }
};

