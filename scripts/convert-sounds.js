const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');
const { SOUNDS_SRC, SOUNDS_DIST } = require('./paths');

const SAMPLE_RATE = 11025;

function processDir(dir) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const inputPath = path.join(dir, entry.name);
    const relative = path.relative(SOUNDS_SRC, inputPath);
    const outputPath = path.join(SOUNDS_DIST, relative);

    if (entry.isDirectory()) {
      fs.mkdirSync(outputPath, { recursive: true });
      processDir(inputPath);
      continue;
    }

    const ext = path.extname(entry.name).toLowerCase();
    if (ext !== '.wav') continue;

    fs.mkdirSync(path.dirname(outputPath), { recursive: true });

    execSync(
      `ffmpeg -y -i "${inputPath}" -ac 1 -ar ${SAMPLE_RATE} -loglevel panic -map_metadata -1 -acodec pcm_s16le "${outputPath}"`,
      { stdio: 'inherit' }
    );
    console.log('Converted sound', inputPath);
  }
}

module.exports = function buildSounds() {
  fs.mkdirSync(SOUNDS_DIST, { recursive: true });
  processDir(SOUNDS_SRC);
  console.log('Sounds converted');
};