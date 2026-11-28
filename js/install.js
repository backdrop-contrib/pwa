/**
 * @file
 * Show the install block's button when the app can be installed.
 *
 * Browsers that support it fire beforeinstallprompt; the button then opens
 * the browser's own install dialog. iPhone and iPad have no such event, so
 * there the button shows how to add the app from the Share menu. Nothing is
 * shown inside the installed app.
 */

(function (Backdrop, window, document, navigator) {
  'use strict';

  var installEvent = null;

  function isInstalledApp() {
    if (navigator.standalone === true) {
      return true;
    }
    return ['standalone', 'fullscreen', 'minimal-ui'].some(function (mode) {
      return window.matchMedia('(display-mode: ' + mode + ')').matches;
    });
  }

  // iPadOS reports itself as a Mac, so also check for a touch screen.
  function isIos() {
    return /iPad|iPhone|iPod/.test(navigator.userAgent) ||
      (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
  }

  function installBlocks() {
    return Array.prototype.slice.call(document.querySelectorAll('.pwa-install'));
  }

  function setVisible(element, visible) {
    element.hidden = !visible;
    var block = element.closest('.block');
    if (block) {
      block.hidden = !visible;
    }
  }

  function setAllVisible(visible) {
    installBlocks().forEach(function (element) {
      setVisible(element, visible);
    });
  }

  if (isInstalledApp()) {
    return;
  }

  window.addEventListener('beforeinstallprompt', function (event) {
    // Without an install block on the page, leave the browser to it.
    if (!installBlocks().length) {
      return;
    }
    event.preventDefault();
    installEvent = event;
    setAllVisible(true);
  });

  window.addEventListener('appinstalled', function () {
    installEvent = null;
    setAllVisible(false);
  });

  Backdrop.behaviors.pwaInstall = {
    attach: function (context) {
      if (!context.querySelectorAll) {
        return;
      }
      Array.prototype.forEach.call(context.querySelectorAll('.pwa-install'), function (element) {
        if (element.hasAttribute('data-pwa-install-processed')) {
          return;
        }
        element.setAttribute('data-pwa-install-processed', '');
        var button = element.querySelector('.pwa-install__button');
        var help = element.querySelector('.pwa-install__ios');
        var ios = !installEvent && isIos();

        if (installEvent || ios) {
          setVisible(element, true);
        }
        if (ios) {
          button.setAttribute('aria-expanded', 'false');
        }

        button.addEventListener('click', function () {
          if (installEvent) {
            // The event can only prompt once. The browser fires a new one if
            // the visitor dismisses the dialog and can still install later.
            var prompt = installEvent;
            installEvent = null;
            setAllVisible(false);
            prompt.prompt();
          }
          else if (isIos()) {
            help.hidden = !help.hidden;
            button.setAttribute('aria-expanded', help.hidden ? 'false' : 'true');
          }
        });
      });
    }
  };

}(Backdrop, window, document, navigator));
