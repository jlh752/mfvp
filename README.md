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

train yard
town with cars
constgructions site
preschool

train style animation for entities (cars, things in river, etc)

move speed encoder with interface popup (>>>)

haptics
ok - 10 dbl click
no - 54 pulse
happy - 92 92
eat - 12 triple
wave - 13
thank - 86 + 87
whistle - 58 rumble
bin - 107
throw - 3 single
todo convert haptics calls to event bus to reduce includes - have 3 slots for effects

battery + switch + charger + buckboost

saving/loading state?