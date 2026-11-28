<?php
/**
 * @file
 * Admin forms for the PWA module.
 */

/**
 * Form constructor: manifest settings.
 */
function pwa_admin_configuration_manifest($form, &$form_state) {
  $config = config('pwa.settings');
  $form['#config'] = 'pwa.settings';

  $form['intro'] = [
    '#markup' => '<p>' . t('The manifest lets visitors add the site to their home screen as an app. <a href="@url" target="_blank" rel="noopener">Read about web app manifests</a>.', ['@url' => 'https://developer.mozilla.org/en-US/docs/Web/Manifest']) . '</p>',
  ];

  $form['pwa_short_name'] = [
    '#type' => 'textfield',
    '#title' => t('Short name'),
    '#description' => t('Shown under the icon on the home screen. Keep it short: one word or an acronym. Leave empty to use the site name.'),
    '#size' => 20,
    '#maxlength' => 45,
    '#default_value' => $config->get('pwa_short_name'),
  ];

  $form['pwa_name'] = [
    '#type' => 'textfield',
    '#title' => t('Name'),
    '#description' => t('Usually shown on the splash screen while the app starts. Leave empty to use the site name.'),
    '#size' => 40,
    '#maxlength' => 128,
    '#default_value' => $config->get('pwa_name'),
  ];

  $form['pwa_description'] = [
    '#type' => 'textfield',
    '#title' => t('Description'),
    '#description' => t('A short description of the app: why would someone want it?'),
    '#maxlength' => 255,
    '#default_value' => $config->get('pwa_description'),
  ];

  $form['pwa_background_color'] = [
    '#type' => 'color',
    '#title' => t('Background colour'),
    '#description' => t('Background of the splash screen while the app starts.'),
    '#default_value' => $config->get('pwa_background_color'),
  ];

  $form['pwa_theme_color'] = [
    '#type' => 'color',
    '#title' => t('Theme colour'),
    '#description' => t('Colour of the browser or device toolbar around the app.'),
    '#default_value' => $config->get('pwa_theme_color'),
  ];

  $form['pwa_start_url'] = [
    '#type' => 'textfield',
    '#title' => t('Start page'),
    '#description' => t('The page the app opens on, as a path on this site. You can add a query string for analytics, for example <code>/?source=pwa</code>.'),
    '#default_value' => $config->get('pwa_start_url'),
    '#required' => TRUE,
  ];

  $form['pwa_orientation'] = [
    '#type' => 'select',
    '#title' => t('Orientation'),
    '#options' => [
      'any' => t('Any'),
      'natural' => t('Natural (the device default)'),
      'portrait' => t('Portrait'),
      'landscape' => t('Landscape'),
    ],
    '#default_value' => $config->get('pwa_orientation'),
  ];

  $form['pwa_display'] = [
    '#type' => 'select',
    '#title' => t('Display'),
    '#options' => [
      'fullscreen' => t('Full screen'),
      'standalone' => t('Standalone'),
      'minimal-ui' => t('Minimal UI'),
      'browser' => t('Browser'),
    ],
    '#description' => t('Whether the app looks like a web page or a native app. <a href="@url" target="_blank" rel="noopener">Read more at MDN</a>.', ['@url' => 'https://developer.mozilla.org/en-US/docs/Web/Manifest/display']),
    '#default_value' => $config->get('pwa_display'),
  ];

  $form['pwa_apple_status_bar_style'] = [
    '#type' => 'select',
    '#title' => t('Status bar on iPhone and iPad'),
    '#options' => [
      'default' => t('Default (white with dark text)'),
      'black' => t('Black'),
      'black-translucent' => t('Translucent (the page runs under the status bar)'),
    ],
    '#description' => t('How the status bar looks when the app is opened from the home screen. With Translucent, the top of the page sits behind the clock and battery, so the theme must leave room for it.'),
    '#default_value' => $config->get('pwa_apple_status_bar_style'),
    '#states' => [
      'invisible' => [
        ':input[name="pwa_display"]' => ['value' => 'browser'],
      ],
    ],
  ];

  $form['icons'] = [
    '#type' => 'fieldset',
    '#title' => t('Icons'),
    '#description' => t('Upload one square image and the module makes the icons the app needs: 192 and 512 pixels, plain and "maskable". Without an upload the Backdrop icons are used.'),
  ];
  $validators = [
    'file_validate_extensions' => ['png jpg jpeg'],
    'file_validate_is_image' => [],
    // Larger images are scaled down on upload.
    'file_validate_image_resolution' => ['2048x2048', '512x512'],
    'pwa_validate_icon_square' => [],
  ];
  $form['icons']['pwa_icon_fid'] = [
    '#type' => 'managed_file',
    '#title' => t('App icon'),
    '#description' => t('A square PNG or JPEG, at least 512 x 512 pixels. Use a PNG with a transparent background if the icon is not itself square.'),
    '#upload_location' => 'public://pwa/source',
    '#upload_validators' => $validators,
    '#default_value' => $config->get('pwa_icon_fid'),
  ];
  $form['icons']['pwa_icon_maskable_scale'] = [
    '#type' => 'number',
    '#title' => t('Size of the icon in the maskable version'),
    '#description' => t('Android crops maskable icons to a circle, squircle or other shape, so the icon is drawn smaller on the background colour. Only the middle 80% (a circle) is safe from cropping; check the circles below.'),
    '#min' => 40,
    '#max' => 100,
    '#step' => 5,
    '#field_suffix' => '%',
    '#default_value' => $config->get('pwa_icon_maskable_scale'),
  ];
  $form['icons']['pwa_icon_maskable_fid'] = [
    '#type' => 'managed_file',
    '#title' => t('Maskable icon (optional)'),
    '#description' => t('If you have a maskable version of your icon, designed with the important part inside the middle 80%, upload it here instead. It is used edge to edge.'),
    '#upload_location' => 'public://pwa/source',
    '#upload_validators' => $validators,
    '#default_value' => $config->get('pwa_icon_maskable_fid'),
  ];

  $previews = [];
  foreach (_pwa_manifest_file()['icons'] as $icon) {
    $purpose = isset($icon['purpose']) ? $icon['purpose'] : 'any';
    $image = theme('image', [
      'uri' => $icon['src'],
      'width' => 96,
      'height' => 96,
      'alt' => '',
    ]);
    $preview = '<span class="pwa-icon-preview__image">' . $image . '</span>';
    if ($purpose === 'maskable') {
      $preview .= '<span class="pwa-icon-preview__image pwa-icon-preview__image--circle">' . $image . '</span>';
    }
    $caption = (isset($icon['sizes']) ? $icon['sizes'] : '') . ' ' . $purpose;
    $preview .= '<figcaption>' . check_plain($caption) . '</figcaption>';
    $previews[] = '<figure class="pwa-icon-preview">' . $preview . '</figure>';
  }
  $form['icons']['preview'] = [
    '#type' => 'item',
    '#title' => t('Current icons'),
    '#markup' => '<div class="pwa-icon-previews">' . implode('', $previews) . '</div>',
    '#description' => t('Maskable icons are also shown cropped to a circle, the tightest shape a device may use. Icons set in code with <code>hook_pwa_manifest_alter()</code> replace these.'),
  ];
  $form['#attached']['css'][] = backdrop_get_path('module', 'pwa') . '/css/pwa.admin.css';

  $form = system_settings_form($form);
  array_unshift($form['#submit'], 'pwa_admin_configuration_manifest_files_submit');
  $form['#submit'][] = 'pwa_admin_configuration_manifest_icons_submit';
  $form['#submit'][] = 'pwa_admin_clear_cache';
  return $form;
}

/**
 * Form submission handler: record which uploaded files the module uses.
 *
 * Runs before the settings are saved, so the previous file IDs are still in
 * config.
 */
function pwa_admin_configuration_manifest_files_submit($form, &$form_state) {
  $config = config('pwa.settings');
  $values = &$form_state['values'];
  $values['pwa_icon_maskable_scale'] = (int) $values['pwa_icon_maskable_scale'];
  foreach (['pwa_icon_fid', 'pwa_icon_maskable_fid'] as $key) {
    $old = (int) $config->get($key);
    $new = (int) $values[$key];
    $values[$key] = $new;
    if ($old === $new) {
      continue;
    }
    // Releasing the last usage marks the old file temporary; cron deletes it.
    if ($old && ($file = file_load($old))) {
      file_usage_delete($file, 'pwa', 'config', 1);
    }
    if ($new && ($file = file_load($new))) {
      file_usage_add($file, 'pwa', 'config', 1);
    }
  }
}

/**
 * Form submission handler: generate the icons from the saved settings.
 */
function pwa_admin_configuration_manifest_icons_submit($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.icons');
  if (!pwa_icons_generate()) {
    backdrop_set_message(t('The icons could not be generated. Check that the GD image library is installed and that the public files directory is writable.'), 'error');
  }
}

/**
 * Form validation handler for pwa_admin_configuration_manifest().
 */
function pwa_admin_configuration_manifest_validate($form, &$form_state) {
  foreach (['pwa_background_color', 'pwa_theme_color'] as $key) {
    if (!preg_match('/^#[0-9a-fA-F]{6}$/', $form_state['values'][$key])) {
      form_set_error($key, t('Enter a colour as #rrggbb.'));
    }
  }
  if (!_pwa_is_site_path($form_state['values']['pwa_start_url'])) {
    form_set_error('pwa_start_url', t('The start page must be a path on this site, starting with a slash.'));
  }
}

/**
 * Form constructor: service worker settings.
 */
function pwa_admin_configuration_sw($form, &$form_state) {
  $config = config('pwa.settings');
  $form['#config'] = 'pwa.settings';

  $form['pwa_sw_cache_version'] = [
    '#type' => 'number',
    '#title' => t('Cache version'),
    '#description' => t('Changing this number makes every visitor fetch a new service worker and empties their caches. Use it after big changes to the theme or assets.'),
    '#min' => 1,
    '#step' => 1,
    '#default_value' => $config->get('pwa_sw_cache_version'),
    '#required' => TRUE,
  ];

  $form['pwa_sw_phonehome'] = [
    '#type' => 'checkbox',
    '#title' => t('Remove the service worker when it is no longer wanted'),
    '#description' => t('The service worker checks the site every 10 page loads or after 10 minutes idle. If the module has been disabled, or the visitor no longer has permission to use the app, it removes itself and its caches. Without this a removed service worker can keep running for up to a day.'),
    '#default_value' => $config->get('pwa_sw_phonehome'),
  ];

  $form['pwa_sw_debug'] = [
    '#type' => 'checkbox',
    '#title' => t('Show debug messages'),
    '#description' => t('Log what the service worker does in the browser console.'),
    '#default_value' => $config->get('pwa_sw_debug'),
  ];

  $form = system_settings_form($form);
  array_unshift($form['#submit'], 'pwa_admin_configuration_sw_submit');
  $form['#submit'][] = 'pwa_admin_clear_cache';
  return $form;
}

/**
 * Form submission handler: store numbers and booleans with their types.
 */
function pwa_admin_configuration_sw_submit($form, &$form_state) {
  $values = &$form_state['values'];
  $values['pwa_sw_cache_version'] = (int) $values['pwa_sw_cache_version'];
  $values['pwa_sw_phonehome'] = (bool) $values['pwa_sw_phonehome'];
  $values['pwa_sw_debug'] = (bool) $values['pwa_sw_debug'];
}

/**
 * Form constructor: caching rules.
 */
function pwa_admin_configuration_sw_patterns($form, &$form_state) {
  $config = config('pwa.settings');
  $form['#config'] = 'pwa.settings';

  $form['intro'] = [
    '#markup' => '<p>' . t('Pages and files for logged-in users, and for anonymous visitors with a session (a cart, a form message), are never cached, whatever is set here.') . '</p>',
  ];

  $form['pwa_sw_cache_exclude'] = [
    '#type' => 'textarea',
    '#title' => t('Never cache'),
    '#description' => t('Paths matching any of these are never cached. One JavaScript regular expression per line, matched against the path within the site, for example <code>^/admin/.*</code>.'),
    '#default_value' => $config->get('pwa_sw_cache_exclude'),
  ];

  $form['pwa_sw_asset_config'] = [
    '#type' => 'fieldset',
    '#title' => t('Files'),
    '#description' => t('How each type of file is cached. "Cache third party" also caches files from other sites, such as a CDN. The size limit needs the server to send a Content-Length header; files without one are not cached when it is on.'),
    '#tree' => TRUE,
  ];
  $labels = [
    'image' => t('Images'),
    'script' => t('Scripts'),
    'style' => t('Stylesheets'),
    'font' => t('Fonts'),
  ];
  foreach ((array) $config->get('pwa_sw_asset_config') as $type => $settings) {
    if (!isset($labels[$type])) {
      continue;
    }
    $form['pwa_sw_asset_config'][$type] = [
      '#type' => 'fieldset',
      '#title' => $labels[$type],
      '#attributes' => ['class' => ['container-inline']],
    ];
    $form['pwa_sw_asset_config'][$type]['strategy'] = [
      '#type' => 'select',
      '#title' => t('Strategy'),
      '#options' => _pwa_strategy_options() + ['DoNotCache' => t('Do not cache')],
      '#default_value' => $settings['strategy'],
    ];
    $form['pwa_sw_asset_config'][$type]['external'] = [
      '#type' => 'checkbox',
      '#title' => t('Cache third party'),
      '#default_value' => $settings['external'],
    ];
    $form['pwa_sw_asset_config'][$type]['limitMaxSize'] = [
      '#type' => 'checkbox',
      '#title' => t('Limit size'),
      '#default_value' => $settings['limitMaxSize'],
    ];
    $form['pwa_sw_asset_config'][$type]['maxSize'] = [
      '#type' => 'number',
      '#title' => t('Maximum size'),
      '#min' => 1,
      '#step' => 1,
      '#field_suffix' => 'kB',
      '#default_value' => $settings['maxSize'],
    ];
  }

  $form['pwa_sw_patterns_page'] = [
    '#type' => 'textarea',
    '#title' => t('Strategy for particular pages'),
    '#description' => t('Pages use "network first" unless they match a line here. One per line as <code>Strategy|regular expression</code>, for example <code>StaleWhileRevalidate|^/blog/.*</code>. Strategies: @list.', [
      '@list' => implode(', ', array_keys(_pwa_strategy_options())),
    ]),
    '#default_value' => $config->get('pwa_sw_patterns_page'),
  ];

  $form = system_settings_form($form);
  array_unshift($form['#submit'], 'pwa_admin_configuration_sw_patterns_submit');
  $form['#submit'][] = 'pwa_admin_clear_cache';
  return $form;
}

/**
 * Form validation handler for pwa_admin_configuration_sw_patterns().
 */
function pwa_admin_configuration_sw_patterns_validate($form, &$form_state) {
  $values = $form_state['values'];

  foreach (_pwa_lines($values['pwa_sw_cache_exclude']) as $pattern) {
    if (!_pwa_is_valid_regex($pattern)) {
      form_set_error('pwa_sw_cache_exclude', t('%pattern is not a valid regular expression.', ['%pattern' => $pattern]));
    }
  }

  foreach (_pwa_lines($values['pwa_sw_patterns_page']) as $line) {
    $parts = array_map('trim', explode('|', $line, 2));
    if (count($parts) !== 2 || !in_array($parts[0], PWA_SW_STRATEGIES, TRUE) || !_pwa_is_valid_regex($parts[1])) {
      form_set_error('pwa_sw_patterns_page', t('%line must be a strategy and a valid regular expression, separated by |.', ['%line' => $line]));
    }
  }
}

/**
 * Form submission handler: store the file settings with their types.
 */
function pwa_admin_configuration_sw_patterns_submit($form, &$form_state) {
  foreach ($form_state['values']['pwa_sw_asset_config'] as $type => $settings) {
    $form_state['values']['pwa_sw_asset_config'][$type] = [
      'strategy' => (string) $settings['strategy'],
      'limitMaxSize' => (bool) $settings['limitMaxSize'],
      'maxSize' => max(1, (int) $settings['maxSize']),
      'external' => (bool) $settings['external'],
    ];
  }
}

/**
 * Form constructor: precaching.
 */
function pwa_admin_configuration_sw_precache($form, &$form_state) {
  $config = config('pwa.settings');
  $form['#config'] = 'pwa.settings';

  $form['intro'] = [
    '#markup' => '<p>' . t('Precached pages and files are downloaded when the service worker installs, so they are available offline even if the visitor never opened them. They are fetched as an anonymous visitor. The start page and the offline page are always precached. Keep these lists short: every visitor downloads them.') . '</p>',
  ];

  $form['pwa_sw_precache_page'] = [
    '#type' => 'textarea',
    '#title' => t('Pages'),
    '#description' => t('One path per line, for example <code>/about</code>.'),
    '#default_value' => $config->get('pwa_sw_precache_page'),
  ];

  $form['pwa_sw_precache_asset'] = [
    '#type' => 'textarea',
    '#title' => t('Files'),
    '#description' => t('One path per line, for example <code>/themes/mytheme/logo.png</code>. Files that rarely change: logos, fonts, icons.'),
    '#default_value' => $config->get('pwa_sw_precache_asset'),
  ];

  $form = system_settings_form($form);
  $form['#submit'][] = 'pwa_admin_clear_cache';
  return $form;
}

/**
 * Form validation handler for pwa_admin_configuration_sw_precache().
 */
function pwa_admin_configuration_sw_precache_validate($form, &$form_state) {
  foreach (['pwa_sw_precache_page', 'pwa_sw_precache_asset'] as $key) {
    foreach (_pwa_lines($form_state['values'][$key]) as $path) {
      if (!_pwa_is_site_path($path)) {
        form_set_error($key, t('%path must be a path on this site, starting with a slash.', ['%path' => $path]));
      }
    }
  }
}

/**
 * Form submission handler: rebuild the manifest and service worker.
 */
function pwa_admin_clear_cache($form, &$form_state) {
  cache_clear_all('pwa:', 'cache', TRUE);
}

/**
 * The caching strategies, for select lists.
 *
 * @return array
 *   Labels keyed by strategy name.
 */
function _pwa_strategy_options() {
  return [
    'NetworkFirst' => t('Network first'),
    'StaleWhileRevalidate' => t('Stale while revalidate'),
    'CacheFirst' => t('Cache first'),
    'NetworkOnly' => t('Network only'),
    'CacheOnly' => t('Cache only'),
  ];
}

/**
 * Split text into trimmed, non-empty lines.
 *
 * @param string $text
 *   The text.
 *
 * @return string[]
 *   The lines.
 */
function _pwa_lines($text) {
  $lines = array_map('trim', preg_split("/\r\n|\n|\r/", (string) $text));
  return array_values(array_filter($lines, 'strlen'));
}

/**
 * Whether a value is a path on this site: starts with one slash, no scheme.
 *
 * @param string $path
 *   The value to check.
 *
 * @return bool
 *   TRUE for a site path.
 */
function _pwa_is_site_path($path) {
  return is_string($path)
    && strpos($path, '/') === 0
    && strpos($path, '//') !== 0
    && strpos($path, '\\') === FALSE
    && !preg_match('/[\s<>"]/', $path);
}

/**
 * Whether a JavaScript regular expression is also valid in PCRE.
 *
 * Close enough to catch typos; the service worker also skips patterns it
 * can't compile.
 *
 * @param string $pattern
 *   The pattern, without delimiters.
 *
 * @return bool
 *   TRUE if it compiles.
 */
function _pwa_is_valid_regex($pattern) {
  return @preg_match('/' . str_replace('/', '\/', $pattern) . '/', '') !== FALSE;
}

/**
 * Form constructor for the push notification settings.
 */
function pwa_admin_configuration_push($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.push');
  $config = config('pwa.settings');
  $keys = pwa_push_vapid_keys();
  $in_settings = (bool) settings_get('pwa_push_vapid');
  $form['#config'] = 'pwa.settings';

  $form['help'] = [
    '#markup' => '<p>' . t('Logged-in users with the "Receive push notifications" permission can turn notifications on with the Notifications block. Modules send them with <code>pwa_push_send()</code>. On iPhone and iPad, notifications only work in the installed app (iOS 16.4 or later).') . '</p>',
  ];

  $form['keys'] = [
    '#type' => 'fieldset',
    '#title' => t('Keys'),
  ];
  if ($keys) {
    $form['keys']['public'] = [
      '#type' => 'item',
      '#title' => t('Public key'),
      '#markup' => '<code>' . check_plain($keys['public']) . '</code>',
      '#description' => $in_settings ? t('Set in settings.php.') : t('The private key is stored in the database, not in the configuration files. To keep it out of the database, put both keys in settings.php as <code>$settings[\'pwa_push_vapid\']</code>.'),
    ];
  }
  if (!$in_settings) {
    if ($keys) {
      $form['keys']['regenerate_confirm'] = [
        '#type' => 'checkbox',
        '#title' => t('I understand that new keys turn off notifications on every device until each user turns them on again'),
      ];
    }
    $form['keys']['generate'] = [
      '#type' => 'submit',
      '#value' => $keys ? t('Generate new keys') : t('Generate keys'),
      '#submit' => ['pwa_admin_configuration_push_generate'],
      '#validate' => ['pwa_admin_configuration_push_generate_validate'],
      '#limit_validation_errors' => [['regenerate_confirm']],
    ];
  }

  $form['pwa_push_subject'] = [
    '#type' => 'textfield',
    '#title' => t('Contact for the push services'),
    '#description' => t('A <code>mailto:</code> address or an <code>https://</code> URL, sent with every push so the push services can contact the site owner. Required.'),
    '#default_value' => $config->get('pwa_push_subject'),
    '#placeholder' => 'mailto:webmaster@example.com',
    '#maxlength' => 255,
  ];
  $form['pwa_push_ttl'] = [
    '#type' => 'select',
    '#title' => t('Keep undelivered notifications for'),
    '#description' => t('How long a push waits for a device that is off or offline.'),
    '#options' => [
      3600 => t('1 hour'),
      6 * 3600 => t('6 hours'),
      86400 => t('1 day'),
      3 * 86400 => t('3 days'),
      7 * 86400 => t('1 week'),
      28 * 86400 => t('4 weeks'),
    ],
    '#default_value' => $config->get('pwa_push_ttl'),
  ];

  $count = db_query('SELECT COUNT(*) FROM {pwa_push_subscription}')->fetchField();
  $form['status'] = [
    '#type' => 'item',
    '#title' => t('Subscribed devices'),
    '#markup' => (int) $count,
  ];

  $form = system_settings_form($form);
  $form['#submit'][] = 'pwa_admin_clear_cache';
  if (pwa_push_enabled()) {
    $form['actions']['test'] = [
      '#type' => 'submit',
      '#value' => t('Send me a test notification'),
      '#submit' => ['pwa_admin_configuration_push_test'],
      '#limit_validation_errors' => [],
    ];
  }
  return $form;
}

/**
 * Form validation handler for pwa_admin_configuration_push().
 */
function pwa_admin_configuration_push_validate($form, &$form_state) {
  $subject = trim($form_state['values']['pwa_push_subject']);
  $form_state['values']['pwa_push_subject'] = $subject;
  $form_state['values']['pwa_push_ttl'] = (int) $form_state['values']['pwa_push_ttl'];
  if ($subject === '') {
    return;
  }
  if (strpos($subject, 'mailto:') === 0) {
    $valid = valid_email_address(substr($subject, 7));
  }
  else {
    $valid = strpos($subject, 'https://') === 0 && valid_url($subject, TRUE);
  }
  if (!$valid) {
    form_set_error('pwa_push_subject', t('Enter a <code>mailto:</code> address or an <code>https://</code> URL.'));
  }
}

/**
 * Form validation handler: confirm before replacing the keys.
 */
function pwa_admin_configuration_push_generate_validate($form, &$form_state) {
  if (isset($form['keys']['regenerate_confirm']) && empty($form_state['values']['regenerate_confirm'])) {
    form_set_error('regenerate_confirm', t('Tick the box to confirm new keys.'));
  }
}

/**
 * Form submission handler: generate VAPID keys.
 */
function pwa_admin_configuration_push_generate($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.push');
  $keys = pwa_push_generate_keys();
  if (!$keys) {
    backdrop_set_message(t('The keys could not be generated. PHP\'s openssl extension needs a working openssl.cnf; set the OPENSSL_CONF environment variable to its path, or put keys made elsewhere in settings.php.'), 'error');
    return;
  }
  state_set('pwa_push_vapid', $keys);
  // Subscriptions made with the old key can't receive pushes.
  $sids = db_query('SELECT sid FROM {pwa_push_subscription}')->fetchCol();
  pwa_push_delete_subscriptions($sids);
  cache_clear_all('pwa:', 'cache', TRUE);
  backdrop_set_message(t('New keys generated.'));
}

/**
 * Form submission handler: send a test notification to the current user.
 */
function pwa_admin_configuration_push_test($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.push');
  $sent = pwa_push_send([$GLOBALS['user']->uid], [
    'title' => t('Test notification'),
    'body' => t('Push notifications are working on @site.', ['@site' => config_get('system.core', 'site_name')]),
    'url' => 'admin/config/system/pwa/push',
  ]);
  if ($sent) {
    backdrop_set_message(format_plural($sent, 'Sent to 1 device.', 'Sent to @count devices.'));
  }
  else {
    backdrop_set_message(t('Nothing was sent. Turn on notifications with the Notifications block first, on this or another device. Problems are recorded in the site log.'), 'warning');
  }
}

/**
 * Form constructor: send a push notification.
 */
function pwa_admin_push_send($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.push');
  $form['title'] = [
    '#type' => 'textfield',
    '#title' => t('Title'),
    '#maxlength' => 200,
    '#required' => TRUE,
  ];
  $form['body'] = [
    '#type' => 'textarea',
    '#title' => t('Text'),
    '#rows' => 3,
    '#maxlength' => 1000,
  ];
  $form['url'] = [
    '#type' => 'textfield',
    '#title' => t('Link'),
    '#description' => t('A page on this site to open when the notification is tapped, for example <code>node/42</code>. Leave empty for the front page.'),
    '#maxlength' => 255,
  ];
  $count = _pwa_push_subscription_query()->countQuery()->execute()->fetchField();
  $form['recipients'] = [
    '#type' => 'radios',
    '#title' => t('Send to'),
    '#options' => [
      'all' => t('Everyone with notifications on (@count devices)', ['@count' => $count]),
      'users' => t('These users'),
    ],
    '#default_value' => 'users',
  ];
  $form['users'] = [
    '#type' => 'textfield',
    '#title' => t('User names'),
    '#description' => t('Separate names with commas.'),
    '#default_value' => $GLOBALS['user']->name,
    '#maxlength' => 1024,
    '#states' => [
      'visible' => [':input[name="recipients"]' => ['value' => 'users']],
    ],
  ];
  $form['actions'] = ['#type' => 'actions'];
  $form['actions']['submit'] = [
    '#type' => 'submit',
    '#value' => t('Send'),
  ];
  return $form;
}

/**
 * Form validation handler for pwa_admin_push_send().
 */
function pwa_admin_push_send_validate($form, &$form_state) {
  $values = &$form_state['values'];
  $url = trim($values['url']);
  if ($url !== '' && strpos(url($url, ['absolute' => TRUE]), $GLOBALS['base_url'] . '/') !== 0) {
    form_set_error('url', t('The link must be a page on this site.'));
  }
  $uids = [];
  if ($values['recipients'] === 'users') {
    foreach (array_filter(array_map('trim', explode(',', $values['users']))) as $name) {
      $account = user_load_by_name($name);
      if (!$account) {
        form_set_error('users', t('There is no user %name.', ['%name' => $name]));
        continue;
      }
      $uids[] = (int) $account->uid;
    }
    if (!$uids && !form_get_errors()) {
      form_set_error('users', t('Enter at least one user name.'));
    }
  }
  $form_state['pwa_uids'] = $uids;
}

/**
 * Form submission handler for pwa_admin_push_send().
 */
function pwa_admin_push_send_submit($form, &$form_state) {
  module_load_include('inc', 'pwa', 'pwa.push');
  $values = $form_state['values'];
  $uids = $form_state['pwa_uids'];
  if ($values['recipients'] === 'all') {
    $query = _pwa_push_subscription_query();
    $query->addField('s', 'uid');
    $uids = $query->distinct()->execute()->fetchCol();
  }
  $uids = array_values(array_unique(array_map('intval', $uids)));
  $notification = [
    'title' => $values['title'],
    'body' => $values['body'],
    'url' => trim($values['url']),
  ];
  watchdog('pwa', 'Push notification %title sent to @count users.', [
    '%title' => $values['title'],
    '@count' => count($uids),
  ]);
  batch_set([
    'title' => t('Sending notification'),
    'operations' => [['pwa_push_batch_send', [$uids, $notification]]],
    'finished' => 'pwa_push_batch_finished',
    'file' => backdrop_get_path('module', 'pwa') . '/pwa.push.inc',
  ]);
}
