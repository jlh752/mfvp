/*
  This file helps convert spritefusion save files into the tile data
  which can be used in this games scenes.
  Setting up tile indexes by hand didn't seem fun
*/
const fs = require('fs');
const path = require('path');
const defaultScene = require('./default-scene');
const { RAW_SCENES_SRC, SCENES_SRC } = require('./paths');

module.exports = function buildSpritefusion() {
  fs.mkdirSync(SCENES_SRC, { recursive: true });

  for (const file of fs.readdirSync(RAW_SCENES_SRC)) {
    if (path.extname(file) !== '.json') continue;

    const inputPath = path.join(RAW_SCENES_SRC, file);
    const outputPath = path.join(SCENES_SRC, file);

    const sourceJson = JSON.parse(fs.readFileSync(inputPath, 'utf8'));
    const derived = generateTilesAndWalkable(sourceJson);

    let outputJson = fs.existsSync(outputPath)
      ? { ...JSON.parse(fs.readFileSync(outputPath, 'utf8')) }
      : { ...defaultScene };

    Object.assign(outputJson, {
      bg_tiles: derived.bg,
      fg_tiles: derived.fg,
      walkable: derived.walkable,
      src_info: {
        tile_src: outputJson.src_info?.tile_src || "",
        tile_dimensions: outputJson.src_info?.tile_dimensions || derived.tile_dimensions,
        tile_count: outputJson.src_info?.tile_count || derived.tile_count
      }
    });
    //regex makes it easier to read (matching the rough layout of the map)
    const regex = new RegExp(`((\\d+,){${derived.tile_count[0]}})`, 'g');
    const json = JSON.stringify(outputJson).replaceAll("{", "\n{").replaceAll("},", "\n},").replaceAll(",\"", ",\n\t\t\"").replace(regex, '$1\n');
    fs.writeFileSync(outputPath, json);
  }

  console.log('Spritefusion scenes built');
};

function generateTilesAndWalkable(scene) {
  let minx = Infinity, miny = Infinity;
  let maxx = -Infinity, maxy = -Infinity;

  for (const layer of scene.layers) {
    for (const tile of layer.tiles) {
      minx = Math.min(minx, tile.x);
      miny = Math.min(miny, tile.y);
      maxx = Math.max(maxx, tile.x);
      maxy = Math.max(maxy, tile.y);
    }
  }

  const size = scene.tileSize;
  const tilesX = 1 + (maxx - minx) / size;
  const tilesY = 1 + (maxy - miny) / size;

  const bg = Array(tilesX * tilesY).fill(0);
  const fg = Array(tilesX * tilesY).fill(0);
  const walkable = Array(tilesX * tilesY).fill(0);

  for (const layer of scene.layers) {
    for (const tile of layer.tiles) {
      const x = (tile.x - minx) / size;
      const y = (tile.y - miny) / size;
      const idx = x + y * tilesX;
      const id = parseInt(tile.id) + 1;//add 1 so that 0 can represent no tile

      if (layer.name === 'bg') bg[idx] = id;
      else if (layer.name === 'fg') fg[idx] = id;
      else if (layer.name === 'walkable') walkable[idx] = 1;
    }
  }

  return {
    bg, fg, walkable,
    tile_dimensions: [size, size],
    tile_count: [tilesX, tilesY]
  };
}
