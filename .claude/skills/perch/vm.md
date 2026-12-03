Perch: a VM (NAME)
Look: `./perch-vmlook NAME` (lines since your last look) or `... NAME window` (the window in front); `... NAME read x,y,w,h` reads a part from pixels.
Hands: `./perch-act NAME 'click X Y' 'type TEXT' 'key ctrl+s'` (aim at a box's centre; UK keyboard), then `./perch-wait -t 10 -p vm-NAME` and look again.
Lines: `W app 'title' box` window · `F app role 'name' box` focus · `T app box +'words'` · `R box +'text'` read from pixels (may hold mistakes; `[name]` = a picture it knows).
Pixels of a part: `perch-vmlook NAME pixels x,y,w,h`.
