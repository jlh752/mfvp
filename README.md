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
school  train
 |        |
park - garden

redo robot sounds

loading screen

saving/loading current room (and more state?)

transition preset walk dir
transition use shared psrites