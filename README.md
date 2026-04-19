# My First Virtual Pet (MFVP)

get_idf
idf.py fullclean
idf.py build
idf.py flash monitor -p "/dev/ttyACM0"
idf.py menuconfig
esptool.py flash_id

sudo apt-get install build-essential libcairo2-dev libpango1.0-dev libjpeg-dev libgif-dev librsvg2-dev

architecture diagrams

todo
====

transition from freenove dev board
    QIO flash mode
    16MB flash
    enable SPI PSRAM to malloc

yard  - city - dev mode
 |        |  
farm  train
 |        |
park - garden

shrek character
cow and pig friends for farm
door entities that dynamically modify pathing (need to recalc all paths on path change)
    if has door action then run logic on init
flag for nfc items to indicate they are trashable
level specific toys (bell - train)

redo robot sounds

loading screen

saving/loading current room (and more state?)

transition preset walk dir
transition use shared psrites

future enhancements
===
* pokemon style depth
* * character top half has different depth than legs
* * allows for more intricate depth orderings
* * * currently can't really have things you can stand behind and infront of (e.g. pole)
* clean and custom formatting for scene files gen
* scene scaling so works on any resolution
* * scaling algorithms for memory population
* direction path blocking