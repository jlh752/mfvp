const fs = require('fs');
const path = require('path');
const cbor = require('cbor');
const { ASSETS_SRC, ASSETS_DIST } = require('./paths');

module.exports = function buildCbor() {
  fs.mkdirSync(ASSETS_DIST, { recursive: true });

  convertDir(ASSETS_SRC, ASSETS_DIST);
  convertDir(
    path.join(ASSETS_SRC, 'scenes'),
    path.join(ASSETS_DIST, 'scenes')
  );

  console.log('CBOR assets built');
};

function convertDir(inputDir, outputDir) {
  fs.mkdirSync(outputDir, { recursive: true });

  for (const file of fs.readdirSync(inputDir)) {
    const inputPath = path.join(inputDir, file);
    if (fs.lstatSync(inputPath).isDirectory()) continue;
    if (path.extname(file) !== '.json') continue;

    const raw = fs.readFileSync(inputPath, 'utf8')
      .replaceAll('.json', '.cbor');

    const data = JSON.parse(raw);
    const outPath = path.join(
      outputDir,
      path.basename(file, '.json') + '.cbor'
    );

    fs.writeFileSync(outPath, cbor.encodeCanonical(data));
  }
}
