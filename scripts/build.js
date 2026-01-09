const fs = require('fs');
const { ASSETS_DIST } = require('./paths');

const spritefusion = require('./spritefusion');
const buildImages = require('./build-images');
const buildCbor = require('./cbor');

console.log('=== Asset build start ===');

if (fs.existsSync(ASSETS_DIST)) {
  fs.rmSync(ASSETS_DIST, { recursive: true, force: true });
}

spritefusion();
buildImages();
buildCbor();

console.log('=== Asset build complete ===');
