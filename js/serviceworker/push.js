/**
 * @file
 * Show push notifications.
 *
 * Pushes carry no payload. Each one means a message is waiting on the site,
 * so the service worker fetches it with the user's session cookie and shows
 * it. Browsers require a notification for every push, so a general one is
 * shown if the message can't be fetched.
 */

((self, clients, {basePath, push: {messagesUrl, fallback}}, console) => {

  /**
   * Fetch the waiting messages for this device.
   *
   * @return {Promise<Array>}
   */
  async function fetchMessages() {
    const subscription = await self.registration.pushManager.getSubscription();
    if (!subscription) {
      return [];
    }
    const response = await fetch(messagesUrl, {
      method: 'POST',
      credentials: 'same-origin',
      cache: 'no-store',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify({endpoint: subscription.endpoint}),
    });
    if (!response.ok) {
      throw new Error(`PWA push: the site answered ${response.status}`);
    }
    const data = await response.json();
    return Array.isArray(data.messages) ? data.messages : [];
  }

  async function showMessages() {
    let messages = [];
    try {
      messages = await fetchMessages();
    }
    catch (error) {
      console.warn(error);
    }
    if (!messages.length) {
      messages = [fallback];
    }
    await Promise.all(messages.map((message) => {
      const options = {
        body: message.body || '',
        icon: message.icon || fallback.icon || undefined,
        data: {url: message.url || fallback.url},
      };
      if (message.tag) {
        options.tag = message.tag;
      }
      return self.registration.showNotification(message.title || fallback.title, options);
    }));
  }

  self.addEventListener('push', (event) => {
    event.waitUntil(showMessages());
  });

  self.addEventListener('notificationclick', (event) => {
    const {notification} = event;
    notification.close();

    // Only open pages on this site.
    let url = new URL(basePath, self.location.origin).href;
    try {
      const target = new URL(notification.data && notification.data.url, self.location.origin);
      if (target.origin === self.location.origin) {
        url = target.href;
      }
    }
    catch (error) {
      // Keep the front page.
    }

    event.waitUntil(clients.matchAll({type: 'window', includeUncontrolled: true}).then((windows) => {
      const open = windows.find((client) => client.url === url);
      return open ? open.focus() : clients.openWindow(url);
    }));
  });

})(self, clients, pwaSettings, pwaConsole);
