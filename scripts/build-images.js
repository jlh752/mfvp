const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');
const { IMAGES_SRC, IMAGES_DIST } = require('./paths');

module.exports = function buildImages() {
  fs.mkdirSync(IMAGES_DIST, { recursive: true });

  for (const file of fs.readdirSync(IMAGES_SRC)) {
    const ext = path.extname(file).toLowerCase();
    if (!['.png', '.jpg', '.bmp'].includes(ext)) continue;

    const input = path.join(IMAGES_SRC, file);
    const output = path.join(
      IMAGES_DIST,
      path.basename(file, ext) + '.bin'
    );

    execSync(
      `npx lv_img_conv "${input}" -f -c CF_TRUE_COLOR_ALPHA -t bin --binary-format ARGB8565 -o "${output}"`,
      { stdio: 'inherit' }
    );
  }

  console.log('Images converted');
};
