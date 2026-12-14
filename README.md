# Nighthawk PDF Reader

Nighthawk is a native Windows PDF reader with Direct2D rendering, 14 reading modes, page previews, bookmarks, and notes. The desktop app and its website share this repository.

- [Download v1.5.0 for Windows x64](https://github.com/sailin0037/Nighthawk/releases/tag/v1.5.0) for the installer, portable ZIP, SHA-256 checksums, and release notes.
- [Visit the website](https://www.nighthawkpdfreader.app/).

## Repository layout

| Path | Contents |
| --- | --- |
| [`app/`](app/) | C++ desktop app, resources, dependency manifest, and Windows installer script |
| [`website/`](website/) | Vite website, public assets, pages, and build scripts |
| [`wrangler.json`](wrangler.json) | Cloudflare Workers deployment for the website |

## Development

Build the website from the repository root using Node.js 22.12 or later.

```sh
npm ci
npm run dev
npm run build
```

The root build command runs the website workspace and writes the deployable site to `dist/`. Cloudflare builds the website from `main`.

See the [Windows build instructions](app/README.md) for the desktop app. Packaged binaries are published on [GitHub Releases](https://github.com/sailin0037/Nighthawk/releases) separately from the website deployment.
