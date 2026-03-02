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
sound module
implement sounds
    wav as raw pcm cached
    mp3 streamed
    reference cache counter, need to track which sounds for entity have been played (unless preload?)

config as pointers

transition from freenove dev board
    QIO flash mode
    16MB flash
sd card independant module

train yard
town with cars
constgructions site

train style animation for entities (cars, things in river, etc)

music switch
volume encoder with interface popup
move speed encoder with interface popup (>>>)

led stuff

haptics

battery + switch + charger + buckboost

saving/loading state?