# Nighthawk PDF Reader — Website

Official Vite static site for **Nighthawk PDF Reader** ([www.nighthawkpdfreader.app](https://www.nighthawkpdfreader.app/)).

- **Desktop App & Releases (v1.5.0):** [github.com/sailin0037/Nighthawk](https://github.com/sailin0037/Nighthawk)
- **Setup Installer (`Nighthawk-Setup.exe`):** 23.2 MB (`SHA-256: 620a5c93d89a236c73fda9307a511e3339a8ef8141c2151c2cc37809b91f5da7`)
- **Portable ZIP (`Nighthawk-Windows-Portable.zip`):** 27.8 MB (`SHA-256: 2aeeda1ec613b26aef52f7ba4691195e1ba30a447dda28660a0f9c402c7d2d84`)

## Local Build

```sh
npm ci
npm run dev
npm run build
```

`npm run build` optimizes WebP images into `public/`, generates `sitemap.xml` with canonical extensionless URLs, and builds the deployable bundle into `dist/`.
