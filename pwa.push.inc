<?php
/**
 * @file
 * Push notifications for the PWA module.
 *
 * Pushes carry no payload, so nothing needs encrypting: the push only wakes
 * the service worker, which then fetches the message from the site with the
 * visitor's session cookie. Only the VAPID header is signed, with openssl.
 * Messages wait in {pwa_push_message} until fetched or expired.
 */

/**
 * Push services the site may send to, as host names.
 *
 * The site POSTs to the endpoint a browser gives it, so endpoints are limited
 * to these hosts. A leading "*." matches any subdomain.
 */
define('PWA_PUSH_HOSTS', [
  // Chrome, Edge on Android, Samsung Internet, Opera and others.
  'fcm.googleapis.com',
  // Firefox.
  'updates.push.services.mozilla.com',
  // Safari, including iPhone and iPad.
  'web.push.apple.com',
  // Edge on Windows.
  '*.notify.windows.com',
]);

/**
 * Most subscriptions kept per user; the oldest go first.
 */
define('PWA_PUSH_MAX_SUBSCRIPTIONS', 10);

/**
 * Encode a string as base64url without padding.
 */
function _pwa_push_base64url_encode($data) {
  return rtrim(strtr(base64_encode($data), '+/', '-_'), '=');
}

/**
 * Generate a VAPID key pair.
 *
 * @return array|false
 *   An array with 'public' (base64url, uncompressed P-256 point) and
 *   'private' (PEM), or FALSE if openssl could not make a key.
 */
function pwa_push_generate_keys() {
  $options = [
    'curve_name' => 'prime256v1',
    'private_key_type' => OPENSSL_KEYTYPE_EC,
  ];
  $key = openssl_pkey_new($options);
  // PHP on Windows often can't find openssl.cnf; it ships one next to PHP.
  $config = dirname(PHP_BINARY) . '/extras/ssl/openssl.cnf';
  if (!$key && file_exists($config)) {
    $options['config'] = $config;
    $key = openssl_pkey_new($options);
  }
  // Clear the error queue so later openssl calls report their own errors.
  while (openssl_error_string()) {
  }
  if (!$key || !openssl_pkey_export($key, $private, NULL, isset($options['config']) ? ['config' => $options['config']] : [])) {
    return FALSE;
  }
  $details = openssl_pkey_get_details($key);
  $public = "\x04" . str_pad($details['ec']['x'], 32, "\0", STR_PAD_LEFT) . str_pad($details['ec']['y'], 32, "\0", STR_PAD_LEFT);
  return [
    'public' => _pwa_push_base64url_encode($public),
    'private' => $private,
  ];
}

/**
 * The site's VAPID keys.
 *
 * Kept in state (the database), not config, so the private key is never
 * exported with the configuration. settings.php can set them instead:
 * @code
 * $settings['pwa_push_vapid'] = ['public' => '...', 'private' => '-----BEGIN...'];
 * @endcode
 *
 * @return array|null
 *   An array with 'public' and 'private', or NULL if none are set.
 */
function pwa_push_vapid_keys() {
  $keys = settings_get('pwa_push_vapid');
  if (empty($keys)) {
    $keys = state_get('pwa_push_vapid');
  }
  return !empty($keys['public']) && !empty($keys['private']) ? $keys : NULL;
}

/**
 * Whether push notifications are set up and can be sent.
 */
function pwa_push_enabled() {
  return pwa_push_vapid_keys() && config_get('pwa.settings', 'pwa_push_subject');
}

/**
 * Access callback: logged-in users who may receive push notifications.
 */
function pwa_push_access() {
  return user_is_logged_in() && user_access('receive pwa push notifications') && pwa_push_enabled();
}

/**
 * Check that an endpoint is an https URL on a known push service.
 *
 * @param string $endpoint
 *   The endpoint from the browser's push subscription.
 *
 * @return bool
 *   TRUE if the site may send to it.
 */
function pwa_push_endpoint_allowed($endpoint) {
  if (!is_string($endpoint) || strlen($endpoint) > 1024 || !valid_url($endpoint, TRUE)) {
    return FALSE;
  }
  $parts = parse_url($endpoint);
  if (empty($parts['scheme']) || $parts['scheme'] !== 'https' || empty($parts['host']) || isset($parts['port']) || isset($parts['user']) || isset($parts['pass'])) {
    return FALSE;
  }
  $host = strtolower($parts['host']);
  $hosts = PWA_PUSH_HOSTS;
  backdrop_alter('pwa_push_hosts', $hosts);
  foreach ($hosts as $allowed) {
    if (strpos($allowed, '*.') === 0) {
      $suffix = substr($allowed, 1);
      if (strlen($host) > strlen($suffix) && substr($host, -strlen($suffix)) === $suffix) {
        return TRUE;
      }
    }
    elseif ($host === $allowed) {
      return TRUE;
    }
  }
  return FALSE;
}

/**
 * Convert a DER-encoded ECDSA signature to the raw form JWT uses.
 *
 * @param string $der
 *   The signature from openssl_sign().
 *
 * @return string|false
 *   The 64-byte r and s, or FALSE if the signature can't be read.
 */
function _pwa_push_der_to_raw($der) {
  if (strlen($der) < 8 || $der[0] !== "\x30") {
    return FALSE;
  }
  $offset = 2;
  if (ord($der[1]) & 0x80) {
    $offset += ord($der[1]) & 0x7f;
  }
  $raw = '';
  for ($i = 0; $i < 2; $i++) {
    if (!isset($der[$offset + 1]) || $der[$offset] !== "\x02") {
      return FALSE;
    }
    $length = ord($der[$offset + 1]);
    $integer = ltrim(substr($der, $offset + 2, $length), "\0");
    if (strlen($integer) > 32) {
      return FALSE;
    }
    $raw .= str_pad($integer, 32, "\0", STR_PAD_LEFT);
    $offset += 2 + $length;
  }
  return $raw;
}

/**
 * Build the VAPID Authorization header for an endpoint.
 *
 * @param string $endpoint
 *   The push endpoint.
 * @param array $keys
 *   The VAPID keys.
 * @param string $subject
 *   A mailto: or https: contact for the push service.
 *
 * @return string|false
 *   The header value, or FALSE if signing failed.
 */
function _pwa_push_vapid_header($endpoint, array $keys, $subject) {
  $parts = parse_url($endpoint);
  $flags = JSON_UNESCAPED_SLASHES;
  $jwt_header = ['typ' => 'JWT', 'alg' => 'ES256'];
  $header = _pwa_push_base64url_encode(json_encode($jwt_header, $flags));
  $claims = _pwa_push_base64url_encode(json_encode([
    'aud' => $parts['scheme'] . '://' . $parts['host'],
    'exp' => time() + 12 * 3600,
    'sub' => $subject,
  ], $flags));
  $input = $header . '.' . $claims;
  if (!openssl_sign($input, $der, $keys['private'], OPENSSL_ALGO_SHA256)) {
    return FALSE;
  }
  $signature = _pwa_push_der_to_raw($der);
  if ($signature === FALSE) {
    return FALSE;
  }
  return 'vapid t=' . $input . '.' . _pwa_push_base64url_encode($signature) . ', k=' . $keys['public'];
}

/**
 * Keep only the notification fields the service worker uses.
 *
 * @param array $notification
 *   See pwa_push_send().
 *
 * @return array
 *   The cleaned notification.
 */
function _pwa_push_clean_notification(array $notification) {
  $clean = [];
  $limits = [
    'title' => 200,
    'body' => 1000,
    'tag' => 64,
  ];
  foreach ($limits as $key => $limit) {
    if (isset($notification[$key]) && is_scalar($notification[$key])) {
      $clean[$key] = truncate_utf8((string) $notification[$key], $limit, FALSE, TRUE);
    }
  }
  if (!isset($clean['title']) || $clean['title'] === '') {
    $clean['title'] = config_get('system.core', 'site_name');
  }
  // Links and icons on this site only.
  foreach (['url', 'icon'] as $key) {
    if (!empty($notification[$key]) && is_string($notification[$key])) {
      $url = url($notification[$key], ['absolute' => TRUE]);
      if (strpos($url, $GLOBALS['base_url'] . '/') === 0) {
        $clean[$key] = $url;
      }
    }
  }
  return $clean;
}

/**
 * Send a push notification to users.
 *
 * Each of the users' subscribed devices is sent an empty push; its service
 * worker then fetches the message from the site. Sending is done during the
 * request, one device at a time, so send to large groups from cron or a
 * queue.
 *
 * @param int[] $uids
 *   The users to notify. Blocked users and users without the 'receive pwa
 *   push notifications' permission are skipped.
 * @param array $notification
 *   - title: The notification title. Defaults to the site name.
 *   - body: (optional) The text.
 *   - url: (optional) A path or URL on this site to open when the
 *     notification is clicked. Defaults to the front page.
 *   - icon: (optional) A path or URL of an image on this site. Defaults to the
 *     app icon.
 *   - tag: (optional) Notifications with the same tag replace each other.
 *
 * @return int
 *   The number of devices the push service accepted.
 */
function pwa_push_send(array $uids, array $notification) {
  $keys = pwa_push_vapid_keys();
  $subject = config_get('pwa.settings', 'pwa_push_subject');
  $uids = array_filter(array_map('intval', $uids));
  if (!$keys || !$subject || !$uids) {
    return 0;
  }
  $subscriptions = _pwa_push_subscription_query($uids)
    ->fields('s', ['sid', 'endpoint'])
    ->execute()
    ->fetchAllKeyed();
  if (!$subscriptions) {
    return 0;
  }

  $data = json_encode(_pwa_push_clean_notification($notification), JSON_UNESCAPED_SLASHES | JSON_UNESCAPED_UNICODE);
  $ttl = (int) config_get('pwa.settings', 'pwa_push_ttl');
  $sent = 0;
  foreach ($subscriptions as $sid => $endpoint) {
    // Store the message first: the service worker may ask for it before
    // the push service has answered.
    $mid = db_insert('pwa_push_message')
      ->fields([
        'sid' => $sid,
        'data' => $data,
        'created' => REQUEST_TIME,
      ])
      ->execute();
    $code = _pwa_push_request($endpoint, $keys, $subject, $ttl);
    if (in_array($code, [200, 201, 202], TRUE)) {
      db_update('pwa_push_subscription')
        ->fields(['last_used' => REQUEST_TIME])
        ->condition('sid', $sid)
        ->execute();
      $sent++;
      continue;
    }
    if (in_array($code, [404, 410], TRUE)) {
      // The browser has unsubscribed: forget the device.
      pwa_push_delete_subscriptions([$sid]);
      continue;
    }
    db_delete('pwa_push_message')->condition('mid', $mid)->execute();
    watchdog('pwa', 'Push notification to %host failed with status @code.', [
      '%host' => parse_url($endpoint, PHP_URL_HOST),
      '@code' => $code,
    ], WATCHDOG_WARNING);
  }
  return $sent;
}

/**
 * Query the subscriptions of active users who may receive notifications.
 *
 * Users without the permission couldn't fetch the message, so their devices
 * would only show the general fallback notification.
 *
 * @param int[]|null $uids
 *   Limit to these users, or NULL for all users.
 *
 * @return SelectQuery
 *   A query on {pwa_push_subscription}, alias 's', with no fields added.
 */
function _pwa_push_subscription_query($uids = NULL) {
  $query = db_select('pwa_push_subscription', 's');
  $query->innerJoin('users', 'u', 'u.uid = s.uid');
  $query->condition('u.status', 1);
  if ($uids !== NULL) {
    $query->condition('s.uid', $uids ?: [0]);
  }
  $roles = array_keys(user_roles(TRUE, 'receive pwa push notifications'));
  if (!in_array(BACKDROP_AUTHENTICATED_ROLE, $roles)) {
    $with_role = db_select('users_roles', 'ur')
      ->fields('ur', ['uid'])
      ->condition('ur.role', $roles ?: ['']);
    // The site's first user has every permission.
    $query->condition(db_or()->condition('s.uid', 1)->condition('s.uid', $with_role, 'IN'));
  }
  return $query;
}

/**
 * Send one empty push.
 *
 * @return int
 *   The HTTP status from the push service, or 0 if nothing was sent.
 */
function _pwa_push_request($endpoint, array $keys, $subject, $ttl) {
  if (!pwa_push_endpoint_allowed($endpoint)) {
    return 0;
  }
  $authorization = _pwa_push_vapid_header($endpoint, $keys, $subject);
  if (!$authorization) {
    watchdog('pwa', 'Could not sign the push notification. Check the VAPID keys.', [], WATCHDOG_ERROR);
    return 0;
  }
  $response = backdrop_http_request($endpoint, [
    'method' => 'POST',
    'headers' => [
      'Authorization' => $authorization,
      'TTL' => (string) $ttl,
      'Urgency' => 'normal',
    ],
    'data' => '',
    'timeout' => 10,
    // Never follow a push service to somewhere else.
    'max_redirects' => 0,
  ]);
  return (int) $response->code;
}

/**
 * Delete subscriptions and their waiting messages.
 *
 * @param int[] $sids
 *   Subscription IDs.
 */
function pwa_push_delete_subscriptions(array $sids) {
  if ($sids) {
    db_delete('pwa_push_message')->condition('sid', $sids)->execute();
    db_delete('pwa_push_subscription')->condition('sid', $sids)->execute();
  }
}

/**
 * The ID of this browser, from a cookie.
 *
 * Logging in or out clears the browser's storage, and with it the push
 * subscription, but not cookies. The ID lets the site tell whether this
 * user had notifications on for this browser, and so should be subscribed
 * again, or had turned them off.
 *
 * @param bool $create
 *   Set the cookie if the browser has none.
 *
 * @return string
 *   A 32-character hex ID, or '' if there is none.
 */
function pwa_push_device_id($create = FALSE) {
  $name = 'pwa_device';
  if (isset($_COOKIE[$name]) && preg_match('/^[0-9a-f]{32}$/', $_COOKIE[$name])) {
    return $_COOKIE[$name];
  }
  if (!$create) {
    return '';
  }
  $id = bin2hex(backdrop_random_bytes(16));
  $params = session_get_cookie_params();
  $expires = REQUEST_TIME + 5 * 365 * 86400;
  if (PHP_VERSION_ID >= 70300) {
    setcookie($name, $id, [
      'expires' => $expires,
      'path' => $params['path'],
      'domain' => $params['domain'],
      'secure' => TRUE,
      'httponly' => TRUE,
      'samesite' => 'Lax',
    ]);
  }
  else {
    setcookie($name, $id, $expires, $params['path'], $params['domain'], TRUE, TRUE);
  }
  $_COOKIE[$name] = $id;
  return $id;
}

/**
 * Read the JSON body of a POST request.
 *
 * @return array|null
 *   The decoded body, or NULL if this isn't a POST with a JSON object.
 */
function _pwa_push_request_body() {
  if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    return NULL;
  }
  $body = json_decode(file_get_contents('php://input', FALSE, NULL, 0, 4096), TRUE);
  return is_array($body) ? $body : NULL;
}

/**
 * Send a 400 response body.
 */
function _pwa_push_bad_request($message) {
  backdrop_add_http_header('Status', '400 Bad Request');
  return ['status' => 'error', 'error' => $message];
}

/**
 * Page callback: subscribe or unsubscribe the current user's device.
 *
 * Expects a POST with a JSON body {action, endpoint} and the token from the
 * page settings in an X-PWA-Token header.
 */
function pwa_push_subscription_page() {
  global $user;
  $body = _pwa_push_request_body();
  if ($body === NULL) {
    _pwa_push_log('Push subscription refused: the request was not a JSON POST.');
    return _pwa_push_bad_request('POST a JSON object');
  }
  $token = isset($_SERVER['HTTP_X_PWA_TOKEN']) ? $_SERVER['HTTP_X_PWA_TOKEN'] : '';
  if (!backdrop_valid_token($token, 'pwa_push')) {
    _pwa_push_log('Push subscription refused: missing or invalid token (the page may be out of date).');
    return MENU_ACCESS_DENIED;
  }
  $action = isset($body['action']) && is_string($body['action']) ? $body['action'] : '';

  // A problem in the browser, which the site can't otherwise see.
  if ($action === 'error') {
    if (flood_is_allowed('pwa_push_report', 10, 3600, $user->uid)) {
      flood_register_event('pwa_push_report', 3600, $user->uid);
      $stage = isset($body['stage']) && is_string($body['stage']) ? $body['stage'] : '';
      $message = isset($body['message']) && is_string($body['message']) ? $body['message'] : '';
      $severity = $stage === 'denied' ? WATCHDOG_NOTICE : WATCHDOG_WARNING;
      _pwa_push_log('Push notifications not turned on, in the browser at %stage: %message', [
        '%stage' => truncate_utf8($stage, 32),
        '%message' => truncate_utf8($message, 300, FALSE, TRUE),
      ], $severity);
    }
    return ['status' => 'ok'];
  }

  $endpoint = isset($body['endpoint']) ? $body['endpoint'] : '';
  if (!pwa_push_endpoint_allowed($endpoint)) {
    _pwa_push_log('Push subscription refused: %host is not a known push service.', [
      '%host' => is_string($endpoint) ? (string) parse_url($endpoint, PHP_URL_HOST) : '',
    ], WATCHDOG_WARNING);
    return _pwa_push_bad_request('Unknown push service');
  }
  $hash = hash('sha256', $endpoint);

  $device = pwa_push_device_id($action === 'subscribe');

  if ($action === 'unsubscribe') {
    // This subscription, and any this user left on this device before, so
    // the device isn't subscribed again after the next login.
    $query = db_select('pwa_push_subscription', 's')
      ->fields('s', ['sid'])
      ->condition('uid', $user->uid);
    $match = db_or()->condition('endpoint_hash', $hash);
    if ($device) {
      $match->condition('device', $device);
    }
    $sids = $query->condition($match)->execute()->fetchCol();
    pwa_push_delete_subscriptions($sids);
    _pwa_push_log('Push notifications turned off on a device (%host).', [
      '%host' => parse_url($endpoint, PHP_URL_HOST),
    ], WATCHDOG_INFO);
    return ['status' => 'ok'];
  }
  if ($action !== 'subscribe') {
    _pwa_push_log('Push subscription refused: unknown action %action.', [
      '%action' => truncate_utf8($action, 32),
    ], WATCHDOG_WARNING);
    return _pwa_push_bad_request('Unknown action');
  }

  if (!flood_is_allowed('pwa_push_subscribe', 20, 3600, $user->uid)) {
    _pwa_push_log('Push subscription refused: more than 20 attempts in an hour.', [], WATCHDOG_WARNING);
    backdrop_add_http_header('Status', '429 Too Many Requests');
    return ['status' => 'error', 'error' => 'Too many requests'];
  }
  flood_register_event('pwa_push_subscribe', 3600, $user->uid);

  // A subscription belongs to one user: drop it from anyone else first.
  $existing = db_query('SELECT sid, uid FROM {pwa_push_subscription} WHERE endpoint_hash = :hash', [':hash' => $hash])->fetchAllKeyed();
  $other = array_keys(array_diff($existing, [$user->uid]));
  pwa_push_delete_subscriptions($other);
  // Replace this user's old subscription on this device, which logging in
  // or out has made useless.
  $old = db_query('SELECT sid FROM {pwa_push_subscription} WHERE uid = :uid AND device = :device AND endpoint_hash <> :hash', [
    ':uid' => $user->uid,
    ':device' => $device,
    ':hash' => $hash,
  ])->fetchCol();
  pwa_push_delete_subscriptions($old);
  if (!in_array($user->uid, $existing)) {
    db_insert('pwa_push_subscription')
      ->fields([
        'uid' => $user->uid,
        'endpoint' => $endpoint,
        'endpoint_hash' => $hash,
        'device' => $device,
        'created' => REQUEST_TIME,
        'last_used' => 0,
      ])
      ->execute();
  }

  // Keep the newest few devices for each user.
  $sids = db_query('SELECT sid FROM {pwa_push_subscription} WHERE uid = :uid ORDER BY created DESC, sid DESC', [':uid' => $user->uid])->fetchCol();
  pwa_push_delete_subscriptions(array_slice($sids, PWA_PUSH_MAX_SUBSCRIPTIONS));

  _pwa_push_log('Push notifications turned on for a device (%host).', [
    '%host' => parse_url($endpoint, PHP_URL_HOST),
  ], WATCHDOG_INFO);
  return ['status' => 'ok'];
}

/**
 * Log a push subscription event, with the browser it came from.
 *
 * @param string $message
 *   The message, untranslated, as for watchdog().
 * @param array $variables
 *   Placeholders for the message.
 * @param int $severity
 *   A WATCHDOG_* constant.
 */
function _pwa_push_log($message, array $variables = [], $severity = WATCHDOG_NOTICE) {
  $agent = isset($_SERVER['HTTP_USER_AGENT']) ? $_SERVER['HTTP_USER_AGENT'] : '';
  $variables['%browser'] = truncate_utf8($agent, 200, FALSE, TRUE);
  watchdog('pwa', $message . ' Browser: %browser', $variables, $severity);
}

/**
 * Page callback: the next waiting message for the service worker.
 *
 * The service worker POSTs its endpoint after each push. Only the user who
 * owns the subscription gets its messages, one per push.
 */
function pwa_push_messages_page() {
  $body = _pwa_push_request_body();
  if ($body === NULL || empty($body['endpoint']) || !is_string($body['endpoint'])) {
    return _pwa_push_bad_request('POST a JSON object with the endpoint');
  }
  global $user;
  $sid = db_query('SELECT sid FROM {pwa_push_subscription} WHERE endpoint_hash = :hash AND uid = :uid', [
    ':hash' => hash('sha256', $body['endpoint']),
    ':uid' => $user->uid,
  ])->fetchField();
  if (!$sid) {
    return ['messages' => []];
  }
  $ttl = (int) config_get('pwa.settings', 'pwa_push_ttl');
  $message = db_query_range('SELECT mid, data FROM {pwa_push_message} WHERE sid = :sid AND created >= :oldest ORDER BY mid', 0, 1, [
    ':sid' => $sid,
    ':oldest' => REQUEST_TIME - $ttl,
  ])->fetchObject();
  if (!$message) {
    return ['messages' => []];
  }
  db_delete('pwa_push_message')->condition('mid', $message->mid)->execute();
  return ['messages' => [json_decode($message->data, TRUE)]];
}

/**
 * Batch operation: send a notification to some of the recipients.
 *
 * @param int[] $uids
 *   All the recipients.
 * @param array $notification
 *   See pwa_push_send().
 * @param array $context
 *   The batch context.
 */
function pwa_push_batch_send(array $uids, array $notification, array &$context) {
  if (!isset($context['sandbox']['offset'])) {
    $context['sandbox']['offset'] = 0;
    $context['results'] += ['users' => 0, 'devices' => 0];
  }
  $chunk = array_slice($uids, $context['sandbox']['offset'], 10);
  $context['results']['devices'] += pwa_push_send($chunk, $notification);
  $context['results']['users'] += count($chunk);
  $context['sandbox']['offset'] += count($chunk);
  $context['finished'] = $uids ? $context['sandbox']['offset'] / count($uids) : 1;
  $context['message'] = t('Sent to @done of @total users.', [
    '@done' => $context['sandbox']['offset'],
    '@total' => count($uids),
  ]);
}

/**
 * Batch finished callback for pwa_push_batch_send().
 */
function pwa_push_batch_finished($success, $results, $operations) {
  if (!$success) {
    backdrop_set_message(t('Sending stopped with an error. Some users may not have been notified.'), 'error');
    return;
  }
  $results += ['users' => 0, 'devices' => 0];
  backdrop_set_message(t('Notification sent to @devices for @users.', [
    '@devices' => format_plural($results['devices'], '1 device', '@count devices'),
    '@users' => format_plural($results['users'], '1 user', '@count users'),
  ]));
}
