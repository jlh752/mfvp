# My First Virtual Pet (MFVP)

get_idf
idf.py fullclean
idf.py build
idf.py flash monitor -p "/dev/ttyACM0"
idf.py menuconfig

sudo apt-get install build-essential libcairo2-dev libpango1.0-dev libjpeg-dev libgif-dev librsvg2-dev

architecture diagrams

todo
====
sound module
implement sounds

interact ping effect

crave dissapear after a few minutes

spawn random and throw won't pick cell occupied by entity

bin spawn position
    throwaway state machine
    level can override bin by having own entity with bin event and not specifying bin position

throw toy to friend (or friend to pet) logic
friends randomly pickup food or toys and can eat it when pressed

music switch
volume encoder with interface popup
move speed encoder with interface popup (>>>)

led stuff

gather here button
pet switch button - pet need an indicator?
    pet runs away and new one walks in

haptics

battery + switch + charger + buckboost


switches to toggle
    thought bubbles

saving/loading state?

screen
nfc zone
power switch
music switch
volume knob
speed knob
gather button
pet switch button