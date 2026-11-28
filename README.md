Progressive Web App
===================

Makes a Backdrop site a Progressive Web App (PWA): visitors can install it on their phone or desktop like an app, and pages they have visited keep working when the connection drops. It adds a [web app manifest](https://developer.mozilla.org/en-US/docs/Web/Manifest) and a [service worker](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API) built on [Workbox](https://developer.chrome.com/docs/workbox).

2.x is a port of the Drupal 7.x-2.x branch. It replaces 1.x; see "Upgrading from 1.x" below.

Requirements
------------

- **HTTPS.** Browsers only install service workers on secure sites (and on `localhost` for testing).
- **The GD image library** (standard in PHP builds) to make icons from an uploaded image.

Installation
------------

Install this module using the [official Backdrop CMS instructions](https://docs.backdropcms.org/documentation/extend-with-modules).

On install, anonymous and authenticated users get the "Access Progressive Web App" permission.

Configuration
-------------

Go to **Configuration > System > Progressive Web App** (`admin/config/system/pwa`).

- **Manifest:** app name, short name, description, colours, start page, orientation, display mode, the iPhone and iPad status bar, and icons (see below).
- **Service worker:** cache version (change it to make every visitor fetch fresh files), automatic removal and debug messages.
- **Caching:** paths that are never cached, how each type of file is cached, and the strategy for particular pages.
- **Precaching:** pages and files to download when the service worker installs, so they work offline before they have been visited.

Permissions:

- **Access Progressive Web App:** visitors with this get the service worker.
- **Administer Progressive Web App manifest:** the Manifest tab.
- **Administer Progressive Web App service worker:** the other tabs. Marked as restricted: what it sets runs in every visitor's browser.

Icons
-----

Upload one square PNG or JPEG, at least 512 x 512 pixels, on the Manifest tab. The module makes:

- 192 and 512 pixel icons, as uploaded (transparency kept);
- 192 and 512 pixel **maskable** icons. Android crops these to a circle, squircle or other shape, so the icon is drawn smaller, centred on the background colour. Set how big with "Size of the icon in the maskable version"; the preview shows each maskable icon cropped to the 80% safe zone. If you have a maskable icon designed for this, upload it in the optional second field and it is used edge to edge.

Every icon is redrawn and saved as PNG, so nothing but the image itself is kept from the upload. SVG is not accepted: an SVG opened at its own URL can run script. The icons are saved in `files/pwa/icons/` with a new name each time, so devices fetch the new ones. Apple devices get the 192 pixel maskable icon, as they don't use transparency.

Without an upload the Backdrop icons are used. Icons set in code with `hook_pwa_manifest_alter()` replace both.

iPhone and iPad
---------------

Unless the display mode is Browser, pages also get the home screen web app tags: `apple-mobile-web-app-capable`, `mobile-web-app-capable`, the status bar style and `apple-mobile-web-app-title` (the short name). Safari takes most of the rest from the manifest. The status bar can be Default, Black or Translucent; with Translucent the page runs under the clock and battery, so the theme must leave room at the top. Splash screens are not generated.

Install button
--------------

Place the **Install app** block (Layouts) where you want visitors to be offered the app; the block's visibility conditions decide which pages. It stays hidden until it can do something:

- in browsers that can install the app (Chrome, Edge, Samsung Internet and others), it appears once the browser says the app is installable, and opens the browser's own install dialog;
- on iPhone and iPad, which have no install dialog, it shows instructions for adding the app from the Share menu;
- it never appears inside the installed app, or once the app has been installed.

The button text and the iPhone and iPad instructions can be changed in the block's settings. Pages without the block leave installing to the browser.

Push notifications
------------------

For logged-in users. On the **Push notifications** tab, generate the keys and enter a contact (`mailto:` or `https://`) for the push services. Give roles the **Receive push notifications** permission and place the **Notifications** block, which turns notifications on or off for the device. Other modules send them:

```php
module_load_include('inc', 'pwa', 'pwa.push');
pwa_push_send([$uid], [
  'title' => t('New booking'),
  'body' => t('Pitch 12, 3 nights'),
  'url' => 'node/42',
]);
```

How it works: the push carries no data, so nothing is encrypted and no extra library is needed; the VAPID header is signed with PHP's openssl. The message waits on the site, and the service worker fetches it with the user's session after the push wakes it, so only that user can read it. Pushes are only sent to the known push services (Google, Mozilla, Apple, Microsoft); add others with `hook_pwa_push_hosts_alter()`. Sending happens during the request, one device at a time, so send to large groups from cron or a queue.

- The private key is kept in the database (state), not in config. To keep it in settings.php: `$settings['pwa_push_vapid'] = ['public' => '...', 'private' => '...'];`.
- Logging in or out clears the device's subscription (the module sends `Clear-Site-Data`). Users who had notifications on are subscribed again on their next page, without being asked, as long as the browser still allows notifications.
- On iPhone and iPad, notifications only work in the installed app (iOS 16.4 or later); the block says so.
- On Android, notifications from web apps go to the notification shade with a sound, but don't pop up on screen. Only the user can change that, on their phone: long-press the app's icon, then **App info > Notifications**, tap the site's notification category and turn on **Pop on screen** (on some phones, choose **Alert** or "Show as pop-up"). In Chrome without installing, it's under **Chrome > Settings > Notifications > Sites**.
- On Windows, PHP may not find `openssl.cnf` when generating keys. The module tries the copy that comes with PHP; otherwise set `OPENSSL_CONF`.

What gets cached
----------------

- **Pages** are fetched from the network first. A copy is kept so the page works offline; if there is no copy, the offline page is shown.
- **Scripts and stylesheets** are served from the cache and refreshed in the background. **Images and fonts** are served from the cache when present. Each type can be changed on the Caching tab.
- **The start page and the offline page** are downloaded when the service worker installs.

What is never cached:

- **Pages for logged-in users, and for anonymous visitors with session data** (a cart, checkout details, a status message). Backdrop marks these responses with an `X-PWA-Cache: no-store` header and the service worker skips them, whatever the caching settings say. Static files such as CSS and JS are still cached.
- **Paths on the "Never cache" list.** By default `/admin`, `/user/reset` (one-time login links) and the module's own `/pwa` paths.
- **Precached pages** are always fetched as an anonymous visitor, so they never hold a logged-in user's content.

When someone **logs in or out**, the site sends a `Clear-Site-Data` header. The browser deletes the service worker and everything it cached, so nothing from one session is shown in the next. The service worker installs again on the next page.

The service worker also **removes itself** when the module is disabled or the visitor loses the "Access Progressive Web App" permission. It checks every 10 page loads or after 10 minutes idle. This can be turned off on the Service worker tab.

Upgrading from 1.x
------------------

Run `update.php` after replacing the module. The updates:

- keep the manifest settings;
- turn the 1.x "Exclude URLs patterns" into "Never cache" patterns anchored to the start of the path (`admin/.*` becomes `^/admin/.*`), and add `^/pwa/.*`;
- turn "URLs to cache on install" into precached pages (`/` and `/offline` are dropped: 2.x always precaches the start page and the offline page);
- split the "Administer Progressive Web App configuration" permission into the two new admin permissions, for every role that had it;
- delete the old `files/pwa/manifest.json`. The manifest is now served from `/manifest.webmanifest`.

Custom icons set with `hook_pwa_manifest_alter()` keep working.

Extending
---------

See `pwa.api.php`:

- `hook_pwa_manifest_alter()`: change the manifest, for example to set your own icons.
- `hook_pwa_serviceworker_data_alter()`: change the settings passed to the service worker.
- `hook_pwa_serviceworker_script_alter()`: add your own scripts to the service worker. Workbox's core, routing, strategies and expiration modules are available.

Troubleshooting
---------------

If the service worker gets in the way (an old page keeps appearing, a login link doesn't work), remove it from your own browser:

- **Chrome or Edge:** DevTools > Application > Storage > **Clear site data**. This takes effect immediately.
- **Firefox:** Settings > Privacy & Security > Cookies and Site Data > Manage Data, then remove the site.
- To browse without it temporarily: DevTools > Application > Service workers > **Bypass for network**.

To remove it for every visitor, disable the module, or remove the "Access Progressive Web App" permission. Each visitor's service worker removes itself at its next check.

Third-party code
----------------

`js/workbox/` holds the production builds of [Workbox](https://github.com/GoogleChrome/workbox) 7.4.1 (`workbox-core`, `workbox-routing`, `workbox-strategies`, `workbox-expiration`), copied unchanged from npm. Workbox is MIT licensed; see `js/workbox/LICENSE.txt`. It is bundled so that no script is loaded from a CDN.

License
-------

This project is GPL v2 or later software. See the LICENSE.txt file in this directory for the complete text.

Security
--------

Reviewed on 28 November 2026 for the kinds of vulnerability reported in the Drupal security advisories of 7 October to 25 November 2026. Those advisories were for Drupal 10/11 and do not apply to Backdrop directly; this module was checked for the same classes of mistake.

Please report security issues privately to security@backdropcms.org, not in the issue queue.

Current Maintainers
-------------------

- [Richard Peacock](https://github.com/swampopus)
- [Steve Moorhouse (albanycomputers)](https://github.com/albanycomputers)
- Additional maintainers welcomed.

Credits
-------

Ported to Backdrop by [Herb v/d Dool](https://github.com/herbdool). 2.x ported from the Drupal 7.x-2.x branch by [Steve Moorhouse](https://github.com/albanycomputers).

Based on the PWA module for Drupal, written and maintained by many contributors, including:

- [rupl](https://www.drupal.org/u/rupl)
- [nod_](https://www.drupal.org/u/nod_)
- [Alex Borsody](https://www.drupal.org/u/alexborsody)
