export default {
  fetch(request, env) {
    const url = new URL(request.url);
    if (url.hostname === 'nighthawkpdfreader.app') {
      url.protocol = 'https:';
      url.hostname = 'www.nighthawkpdfreader.app';
      return Response.redirect(url, 301);
    }
    return env.ASSETS.fetch(request);
  }
};
