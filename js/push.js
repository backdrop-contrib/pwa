/**
 * @file
 * Turn push notifications on or off for this device.
 *
 * Runs the Notifications block, and on other pages subscribes the device
 * again for users who had notifications on in this browser: logging in or
 * out clears the browser's subscription, but not its permission.
 */

(function (Backdrop, window, document, navigator) {
  'use strict';

  var settings = Backdrop.settings.pwa && Backdrop.settings.pwa.push;
  if (!settings) {
    return;
  }
  var supported = 'serviceWorker' in navigator && 'PushManager' in window && 'Notification' in window;

  function isInstalledApp() {
    return navigator.standalone === true ||
      window.matchMedia('(display-mode: standalone)').matches ||
      window.matchMedia('(display-mode: fullscreen)').matches;
  }

  function isIos() {
    return /iPad|iPhone|iPod/.test(navigator.userAgent) ||
      (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
  }

  function keyBytes() {
    var key = settings.publicKey.replace(/-/g, '+').replace(/_/g, '/');
    var raw = window.atob(key + '==='.slice((key.length + 3) % 4));
    var bytes = new Uint8Array(raw.length);
    for (var i = 0; i < raw.length; i++) {
      bytes[i] = raw.charCodeAt(i);
    }
    return bytes;
  }

  // Whether a subscription was made with the site's current key.
  function sameKey(subscription) {
    var key = subscription.options && subscription.options.applicationServerKey;
    if (!key) {
      return true;
    }
    var current = keyBytes();
    var old = new Uint8Array(key);
    return old.length === current.length && old.every(function (byte, i) {
      return byte === current[i];
    });
  }

  function tell(action, endpoint) {
    return window.fetch(settings.url, {
      method: 'POST',
      credentials: 'same-origin',
      headers: {
        'Content-Type': 'application/json',
        'X-PWA-Token': settings.token
      },
      body: JSON.stringify({action: action, endpoint: endpoint})
    }).then(function (response) {
      if (!response.ok) {
        throw new Error('PWA push: the site answered ' + response.status);
      }
      return response;
    });
  }

  /**
   * Tell the site why notifications couldn't be turned on, for its log.
   *
   * @param {string} stage
   *   Where it went wrong.
   * @param {*} error
   *   An Error, or a short description.
   * @param {boolean} once
   *   Report it only once per browser session.
   */
  function report(stage, error, once) {
    var key = 'pwa-push-reported-' + stage;
    try {
      if (once && window.sessionStorage.getItem(key)) {
        return;
      }
      if (once) {
        window.sessionStorage.setItem(key, '1');
      }
    }
    catch (e) {
      // Without storage, report anyway; the site limits how often.
    }
    var message = error && error.name ? error.name + ': ' + error.message : String(error || '');
    window.fetch(settings.url, {
      method: 'POST',
      credentials: 'same-origin',
      headers: {
        'Content-Type': 'application/json',
        'X-PWA-Token': settings.token
      },
      body: JSON.stringify({action: 'error', stage: stage, message: message})
    }).catch(function () {
      // Nothing more can be done.
    });
  }

  // Mark which step failed, for the report.
  function failedAt(stage) {
    return function (error) {
      if (error && typeof error === 'object' && !error.pwaStage) {
        error.pwaStage = stage;
      }
      throw error;
    };
  }

  function currentSubscription() {
    return navigator.serviceWorker.ready.then(function (registration) {
      return registration.pushManager.getSubscription();
    });
  }

  function subscribe() {
    return navigator.serviceWorker.ready.then(function (registration) {
      return registration.pushManager.getSubscription().then(function (subscription) {
        if (subscription && sameKey(subscription)) {
          return subscription;
        }
        // Made with an old key: it can't receive pushes from the site now.
        var removed = subscription ? subscription.unsubscribe() : Promise.resolve();
        return removed.then(function () {
          return registration.pushManager.subscribe({
            userVisibleOnly: true,
            applicationServerKey: keyBytes()
          });
        });
      }).catch(failedAt('browser subscribe'));
    }).then(function (subscription) {
      return tell('subscribe', subscription.endpoint).then(function () {
        return subscription;
      }, function (error) {
        error.pwaStage = 'site';
        // Don't leave a subscription the site doesn't know about.
        return subscription.unsubscribe().then(function () {
          throw error;
        });
      });
    });
  }

  function unsubscribe() {
    return currentSubscription().then(function (subscription) {
      if (!subscription) {
        return;
      }
      return tell('unsubscribe', subscription.endpoint).catch(function (error) {
        window.console && console.warn(error);
      }).then(function () {
        return subscription.unsubscribe();
      });
    });
  }

  // Subscribe again after logging in, if the user had notifications on in
  // this browser. The site knows from a cookie that survives logging in.
  if (supported && settings.resubscribe && Notification.permission === 'granted') {
    currentSubscription().then(function (subscription) {
      if (!subscription || !sameKey(subscription)) {
        return subscribe();
      }
    }).catch(function (error) {
      window.console && console.warn(error);
      report('resubscribe after login (' + (error.pwaStage || 'unknown') + ')', error, true);
    });
  }

  Backdrop.behaviors.pwaPush = {
    attach: function (context) {
      if (!context.querySelectorAll) {
        return;
      }
      Array.prototype.forEach.call(context.querySelectorAll('.pwa-push'), function (element) {
        if (element.hasAttribute('data-pwa-push-processed')) {
          return;
        }
        element.setAttribute('data-pwa-push-processed', '');
        var button = element.querySelector('.pwa-push__button');
        var status = element.querySelector('.pwa-push__status');
        var block = element.closest('.block');

        function show() {
          element.hidden = false;
          if (block) {
            block.hidden = false;
          }
        }

        function setState(state, message) {
          button.setAttribute('data-state', state);
          button.hidden = state === 'install';
          button.disabled = state === 'busy' || state === 'blocked';
          if (state === 'on') {
            button.textContent = Backdrop.t('Turn off notifications');
          }
          else if (state === 'off') {
            button.textContent = Backdrop.t('Turn on notifications');
          }
          if (state === 'blocked') {
            message = Backdrop.t('Notifications are blocked for this site. Allow them in your browser settings, then reload the page.');
          }
          if (state === 'install') {
            message = Backdrop.t('To get notifications, add this site to your Home Screen first: tap the Share button, then "Add to Home Screen". Then open it from the Home Screen.');
          }
          status.textContent = message || '';
          status.hidden = !message;
        }

        function refresh(message) {
          if (Notification.permission === 'denied') {
            setState('blocked');
            return Promise.resolve();
          }
          return currentSubscription().then(function (subscription) {
            setState(subscription ? 'on' : 'off', message);
          });
        }

        if (!supported) {
          // iPhone and iPad only allow notifications in the installed app.
          if (isIos() && !isInstalledApp()) {
            setState('install');
            show();
          }
          else {
            report('unsupported', 'This browser has no push support', true);
          }
          return;
        }
        show();
        if (Notification.permission === 'denied') {
          report('blocked', 'Notifications are blocked for the site in this browser', true);
        }
        refresh();

        // The button stays disabled until the service worker is running.
        var ready = false;
        navigator.serviceWorker.ready.then(function () {
          ready = true;
        });
        window.setTimeout(function () {
          if (!ready) {
            report('service worker', 'Not running after 15 seconds', true);
          }
        }, 15000);

        button.addEventListener('click', function () {
          var on = button.getAttribute('data-state') === 'on';
          setState('busy');
          var change = on ? unsubscribe() : Notification.requestPermission().then(function (permission) {
            if (permission === 'granted') {
              return subscribe();
            }
            report('denied', 'The browser\'s permission question was answered: ' + permission);
          });
          change.then(function () {
            return refresh();
          }, function (error) {
            window.console && console.warn(error);
            report(on ? 'turn off' : (error.pwaStage || 'turn on'), error);
            return refresh(Backdrop.t('Something went wrong. Please try again.'));
          });
        });
      });
    }
  };

}(Backdrop, window, document, navigator));
