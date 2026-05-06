simple script(?) that presses F10 5 seconds after detecting that F9 was pressed.
made with the most bare bones dependencies that i could find:
    - libinput
    - libudev
    - libxkbcommon
    - uinput

# Compile it
```sh
gcc -o main main.c -linput -ludev -lxkbcommon
```
