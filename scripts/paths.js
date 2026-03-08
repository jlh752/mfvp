const path = require('path');

const PROJECT_ROOT = path.resolve(__dirname, '..');

const ASSETS_SRC = path.join(PROJECT_ROOT, 'assets', 'src');
const ASSETS_DIST = path.join(PROJECT_ROOT, 'assets', 'dist');

const RAW_SCENES_SRC = path.join(ASSETS_SRC, 'raw_scenes');
const SCENES_SRC = path.join(ASSETS_SRC, 'scenes');

const IMAGES_SRC = path.join(ASSETS_SRC, 'images');
const IMAGES_DIST = path.join(ASSETS_DIST, 'images');

const SOUNDS_SRC = path.join(ASSETS_SRC, 'sound');
const SOUNDS_DIST = path.join(ASSETS_DIST, 'sound');

module.exports = {
  PROJECT_ROOT,
  ASSETS_SRC,
  ASSETS_DIST,
  RAW_SCENES_SRC,
  SCENES_SRC,
  IMAGES_SRC,
  IMAGES_DIST,
  SOUNDS_SRC,
  SOUNDS_DIST
};
