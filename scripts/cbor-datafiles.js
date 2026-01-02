/*
  convert the human readable json into cbor
*/
const cbor = require('cbor');
const fs = require('fs');
const path = require('path');

const ASSETS_ROOT = path.join(__dirname, '../assets');
const DIST_ROOT = path.join(ASSETS_ROOT, 'dist');

if (fs.existsSync(DIST_ROOT)) {
  fs.rmSync(DIST_ROOT, { recursive: true, force: true });
}

convertDir(ASSETS_ROOT, DIST_ROOT);
convertDir(path.join(ASSETS_ROOT, 'scenes'), path.join(DIST_ROOT, 'scenes'));

function convertDir(inputDir, outputDir) {
  if (!fs.existsSync(outputDir)) {
    fs.mkdirSync(outputDir, { recursive: true });
  }

  const files = fs.readdirSync(inputDir);

  files.forEach(file => {
    const inputPath = path.join(inputDir, file);
    
    if (fs.lstatSync(inputPath).isDirectory()) return;

    const ext = path.extname(file).toLowerCase();
    if (ext !== '.json') return;

    const outputPath = path.join(outputDir, path.basename(file, ext) + '.cbor');

    console.log(`Processing ${file}`);

    try {
      const rawData = fs.readFileSync(inputPath, 'utf8').replaceAll(".json", ".cbor");
      const jsonData = JSON.parse(rawData);
      const cborBuffer = cbor.encodeCanonical(jsonData);
      fs.writeFileSync(outputPath, cborBuffer);
      console.log(`Converted: ${file} -> ${cborBuffer.length} bytes`);
    }
    catch (err) {
      console.error(`Failed processing ${file}:`, err);
    }
  });
}