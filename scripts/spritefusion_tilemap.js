/*
  This file helps convert spritefusion save files into the tile data
  which can be used in this games scenes.
  Setting up tile indexes by hand didn't seem fun
*/
const fs = require('fs');
const path = require('path');

const inputDir = path.join(__dirname, '../assets/raw_scenes');
const outputDir = path.join(__dirname, '../assets/processed_scenes');

if (!fs.existsSync(outputDir)) {
  fs.mkdirSync(outputDir);
}

fs.readdirSync(inputDir).forEach(file => {
  if (path.extname(file).toLowerCase() !== '.json') return;

  const inputPath = path.join(inputDir, file);
  const outputPath = path.join(outputDir, file);

  console.log(`Processing ${file}`);

  try {
    const sourceJson = JSON.parse(fs.readFileSync(inputPath, 'utf8'));

    const derived = generateTilesAndWalkable(sourceJson);
    let outputJson;

    if (fs.existsSync(outputPath)) {
      const existingJson = JSON.parse(
        fs.readFileSync(outputPath, 'utf8') || "{}"
      );

      outputJson = {
        ...existingJson,
        bg_tiles: derived.bg,
        fg_tiles: derived.fg,
        walkable: derived.walkable,
        src_info: {
          tile_src: existingJson.src_info?.tile_src || "",
          tile_dimensions: derived.tile_dimensions,
          tile_count: derived.tile_count
        }
      };
    } else {
      outputJson = {
        bg_tiles: derived.bg,
        fg_tiles: derived.fg,
        walkable: derived.walkable,
        src_info: {
          tile_src: "",
          tile_dimensions: derived.tile_dimensions,
          tile_count: derived.tile_count
        }
      };
    }

    //regex makes it easier to read (matching the rough layout of the map)
    const regex = new RegExp(String.raw`((\d+,){${derived.tile_count[0]}})`, "g");
    const json = JSON.stringify(outputJson, null, 0).replace(regex, "$1\n");
    fs.writeFileSync(outputPath, json, 'utf8');
  }
  catch (err) {
    console.error(`Failed processing ${file}:`, err);
  }
});

function generateTilesAndWalkable(scene) {
  let minx = 999999;
  let miny = 999999;
  let maxx = -999999;
  let maxy = -999999;
  for(const layer of scene.layers){
    for(const tile of layer.tiles){
      if(tile.x < minx) minx = tile.x;
      if(tile.y < miny) miny = tile.y;
      if(tile.x > maxx) maxx = tile.x;
      if(tile.y > maxy) maxy = tile.y;
    }
  }

  const size = scene.tileSize;
  const xOffset = minx, yOffset = miny;
  const tilesX = 1 + (maxx - minx) / size, tilesY = 1 + (maxy - miny) / size;
  const arraySize = tilesX * tilesY;
  const bg = Array(arraySize).fill(0);
  const fg = Array(arraySize).fill(0);
  const walkable = Array(arraySize).fill(0);

  for(const layer of scene.layers){
    for(const tile of layer.tiles){
      const xPosition = (tile.x - xOffset) / size;
      const yPosition = (tile.y - yOffset) / size;
      const tileIndex = xPosition + yPosition * tilesX;
      const tileId = parseInt(tile.id) + 1;//add 1 so that 0 can represent no tile
      if(layer.name === "fg")
        fg[tileIndex] = tileId;
      else if(layer.name === "bg")
        bg[tileIndex] = tileId;
      else if(layer.name === "walkable")
        walkable[tileIndex] = 1;
      else
        console.warn(`Unknown layer: ${layer.name}`);
    }
  }

  const walkableBits = packBits(walkable);
  return {
    fg,
    bg,
    walkable: walkableBits,
    tile_dimensions: [size,size],
    tile_count: [tilesX, tilesY]
  };
}

function packBits(bitArray) {
  const packed = [];
  let currentByte = 0;
  let bitsRead = 0;

  for (let i = 0; i < bitArray.length; i++) {
    currentByte = (currentByte << 1) | (bitArray[i] ? 1 : 0);
    bitsRead++;

    if (bitsRead === 8) {
      packed.push(currentByte);
      currentByte = 0;
      bitsRead = 0;
    }
  }

  //padding
  if (bitsRead > 0) {
    currentByte = currentByte << (8 - bitsRead);
    packed.push(currentByte);
  }

  return packed;
}