<?php
/**
 * @file
 * Generate the app icons from an uploaded image.
 *
 * Every icon is drawn again with GD and saved as PNG, so nothing from the
 * uploaded file other than its pixels reaches the generated icons.
 */

/**
 * Sizes generated for each purpose.
 */
define('PWA_ICON_SIZES', [192, 512]);

/**
 * Directory for the generated icons.
 */
define('PWA_ICON_DIRECTORY', 'public://pwa/icons');

/**
 * Generate the icons from the uploaded images and store the list in config.
 *
 * With no icon uploaded the list is emptied, and the manifest falls back to
 * the module's default icons.
 *
 * @return bool
 *   TRUE on success, FALSE if an image could not be read or written.
 */
function pwa_icons_generate() {
  $config = config('pwa.settings');
  $old = (array) $config->get('pwa_icons');

  $icons = [];
  $icon_file = ($fid = $config->get('pwa_icon_fid')) ? file_load($fid) : NULL;
  if ($icon_file) {
    $source = _pwa_icon_load($icon_file->uri);
    if (!$source) {
      return FALSE;
    }

    $maskable_file = ($fid = $config->get('pwa_icon_maskable_fid')) ? file_load($fid) : NULL;
    $maskable_source = $maskable_file ? _pwa_icon_load($maskable_file->uri) : NULL;
    $background = $config->get('pwa_background_color');
    $scale = max(40, min(100, (int) $config->get('pwa_icon_maskable_scale'))) / 100;

    $directory = PWA_ICON_DIRECTORY;
    if (!file_prepare_directory($directory, FILE_CREATE_DIRECTORY | FILE_MODIFY_PERMISSIONS)) {
      return FALSE;
    }
    // A new name each time, so browsers and the service worker fetch the new
    // icons rather than a cached copy.
    $stamp = REQUEST_TIME;

    foreach (PWA_ICON_SIZES as $size) {
      $any = _pwa_icon_draw($source, $size, 1, NULL);
      $uri = $directory . '/icon-' . $size . '-' . $stamp . '.png';
      if (!$any || !_pwa_icon_save($any, $uri)) {
        return FALSE;
      }
      $icons[] = ['uri' => $uri, 'size' => $size, 'purpose' => 'any'];

      // Maskable: the uploaded maskable icon edge to edge, or the main icon
      // scaled into the safe zone on the background colour.
      if ($maskable_source) {
        $maskable = _pwa_icon_draw($maskable_source, $size, 1, $background);
      }
      else {
        $maskable = _pwa_icon_draw($source, $size, $scale, $background);
      }
      $uri = $directory . '/icon-maskable-' . $size . '-' . $stamp . '.png';
      if (!$maskable || !_pwa_icon_save($maskable, $uri)) {
        return FALSE;
      }
      $icons[] = ['uri' => $uri, 'size' => $size, 'purpose' => 'maskable'];
    }
  }

  $config->set('pwa_icons', $icons);
  $config->save();

  // Remove the icons this replaces.
  $kept = array_column($icons, 'uri');
  foreach ($old as $icon) {
    if (!empty($icon['uri']) && !in_array($icon['uri'], $kept, TRUE) && strpos($icon['uri'], PWA_ICON_DIRECTORY . '/') === 0) {
      file_unmanaged_delete($icon['uri']);
    }
  }
  return TRUE;
}

/**
 * Load an image file as a GD image.
 *
 * @param string $uri
 *   The image URI.
 *
 * @return resource|object|null
 *   The GD image, or NULL if it can't be read.
 */
function _pwa_icon_load($uri) {
  $data = @file_get_contents($uri);
  if ($data === FALSE) {
    return NULL;
  }
  $image = @imagecreatefromstring($data);
  return $image ?: NULL;
}

/**
 * Draw a square icon.
 *
 * @param resource|object $source
 *   The source GD image.
 * @param int $size
 *   Width and height of the icon in pixels.
 * @param float $scale
 *   How much of the icon the source fills, from 0.4 to 1.
 * @param string|null $background
 *   A #rrggbb colour to fill the icon with, or NULL for transparent.
 *
 * @return resource|object|null
 *   The icon as a GD image, or NULL on failure.
 */
function _pwa_icon_draw($source, $size, $scale, $background) {
  $icon = imagecreatetruecolor($size, $size);
  if (!$icon) {
    return NULL;
  }
  imagealphablending($icon, FALSE);
  imagesavealpha($icon, TRUE);
  if ($background && preg_match('/^#([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i', $background, $rgb)) {
    $fill = imagecolorallocate($icon, hexdec($rgb[1]), hexdec($rgb[2]), hexdec($rgb[3]));
  }
  else {
    $fill = imagecolorallocatealpha($icon, 0, 0, 0, 127);
  }
  imagefilledrectangle($icon, 0, 0, $size - 1, $size - 1, $fill);
  imagealphablending($icon, TRUE);

  // Fit the source inside the target area, centred, keeping its shape.
  $source_width = imagesx($source);
  $source_height = imagesy($source);
  $area = (int) round($size * $scale);
  $ratio = min($area / $source_width, $area / $source_height);
  $width = max(1, (int) round($source_width * $ratio));
  $height = max(1, (int) round($source_height * $ratio));
  $x = (int) floor(($size - $width) / 2);
  $y = (int) floor(($size - $height) / 2);
  imagecopyresampled($icon, $source, $x, $y, 0, 0, $width, $height, $source_width, $source_height);

  imagealphablending($icon, FALSE);
  return $icon;
}

/**
 * Save a GD image as PNG.
 *
 * @param resource|object $image
 *   The GD image.
 * @param string $uri
 *   Where to save it.
 *
 * @return bool
 *   TRUE on success.
 */
function _pwa_icon_save($image, $uri) {
  ob_start();
  $ok = imagepng($image, NULL, 9);
  $data = ob_get_clean();
  return $ok && file_unmanaged_save_data($data, $uri, FILE_EXISTS_REPLACE);
}
