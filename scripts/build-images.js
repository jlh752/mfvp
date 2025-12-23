const { execSync } = require('child_process');
const fs = require('fs');
const path = require('path');

const inputDir = path.join(__dirname, '../images');
const outputDir = path.join(__dirname, '../build_images');

if (!fs.existsSync(outputDir)) {
  fs.mkdirSync(outputDir);
}

fs.readdirSync(inputDir).forEach(file => {
  const ext = path.extname(file).toLowerCase();
  if (['.png', '.jpg', '.bmp'].includes(ext)) {
    const inputPath = path.join(inputDir, file);
    const outputPath = path.join(outputDir, path.basename(file, ext) + '.bin');

    console.log(`Converting ${file} -> ${outputPath}`);
    execSync(`npx lv_img_conv "${inputPath}" -f -c CF_TRUE_COLOR_ALPHA -t bin --binary-format ARGB8565 -o "${outputPath}"`, { stdio: 'inherit' });
  }
});