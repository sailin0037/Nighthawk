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

const AI_DISCOVERY_LINKS = [
  '</llms.txt>; rel="alternate"; type="text/plain"',
  '</llms-full.txt>; rel="alternate"; type="text/plain"',
  '</index.md>; rel="alternate"; type="text/markdown"',
  '</sitemap.xml>; rel="sitemap"; type="application/xml"'
].join(", ");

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

    // 3. Direct AI markdown/text endpoints & Accept: text/markdown negotiation
    const accept = (request.headers.get("accept") || "").toLowerCase();
    const mdIdx = accept.indexOf("text/markdown");
    const htmlIdx = accept.indexOf("text/html");
    const wantsMarkdown = mdIdx !== -1 && (htmlIdx === -1 || mdIdx < htmlIdx);

    let targetMdPath = null;
    if (url.pathname === "/llms.txt") targetMdPath = "/llms.txt";
    else if (url.pathname === "/llms-full.txt") targetMdPath = "/llms-full.txt";
    else if (url.pathname === "/index.md") targetMdPath = "/index.md";
    else if (url.pathname === "/BENCHMARKS.md") targetMdPath = "/BENCHMARKS.md";
    else if (wantsMarkdown && url.pathname === "/") targetMdPath = "/llms.txt";
    else if (wantsMarkdown && url.pathname === "/benchmarks") targetMdPath = "/BENCHMARKS.md";
    else if (wantsMarkdown) targetMdPath = "/llms-full.txt";

    if (targetMdPath) {
      const mdAsset = await env.ASSETS.fetch(new URL(targetMdPath, request.url));
      if (mdAsset && mdAsset.ok) {
        const isTxt = targetMdPath.endsWith(".txt") && !wantsMarkdown;
        return new Response(mdAsset.body, {
          status: 200,
          headers: {
            "Content-Type": isTxt ? "text/plain; charset=utf-8" : "text/markdown; charset=utf-8",
            "Vary": "Accept",
            "X-Robots-Tag": "all",
            "Access-Control-Allow-Origin": "*",
            "Link": AI_DISCOVERY_LINKS
          }
        });
      }
    }

    const assetResponse = await env.ASSETS.fetch(request);
    const contentType = assetResponse.headers.get("Content-Type") || "";
    if (contentType.includes("text/html")) {
      const headers = new Headers(assetResponse.headers);
      headers.set("Vary", "Accept");
      headers.set("Link", AI_DISCOVERY_LINKS);
      return new Response(assetResponse.body, {
        status: assetResponse.status,
        statusText: assetResponse.statusText,
        headers
      });
    }

    return assetResponse;
  }
};
