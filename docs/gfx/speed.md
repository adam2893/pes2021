# Speed of the match picture

Measured on 2 January 2027 on the project owner's MacBook Air (M1, 16 GB, no fan), eleven against eleven in st002, 2560 x 1440 points, after the finding of demonstration B. Other sessions were building and testing all the time (load 25 to 60 on eight cores), so the absolute numbers are those of a busy machine; each comparison was run alternately under the same load. **Not measured yet: a quiet machine.**

## Why it was slow, and why it got better with time

| Suspect | Finding | Confidence |
|---|---|---|
| Translating shaders, making drawing states | only before the first picture: 0.4 s, 1.2 s and once 5.7 s (the first run of a new program). None is made later: a frozen scene shows the same course of speed | confirmed |
| Sending models and pictures to the card | only before the first picture (about 1 GB on the card, unchanged from then on) | confirmed |
| The match engine | 2.5 ms a frame, steady | confirmed |
| The drawing itself | the card was busy all the time at 45 to 50 pictures a second. About seven tenths of its work were corners of models, not points of the picture: the whole stadium and all 22 players were drawn twice in every picture, seen or not | confirmed |
| The speed of the machine | with one and the same frozen picture: about 100 a second for 4 s, then 45, then back to about 70. Nothing in the program changes meanwhile, so the machine's clock does: a short burst, a hard brake, then a balance. Work of other programs draws on the same budget | probable: the clock itself was not read (that needs administrator rights) |

So the improvement over time is not the program warming up. Work of other sessions that ended during the play test would have the same effect; whether any did was not checked.

## What was changed

Parts of models that lie wholly beside the picture, or beside the sun's picture for shadows, are no longer drawn (`scene::may_be_seen`). The picture is the same: 210 pictures from 14 cameras in three stadiums by day and night are equal bit for bit before and after.

| | before | after |
|---|---|---|
| Window, pictures a second, in steps of 5 s | 58, 35, 51, 46, 50, 48, 48, 50, 48 | 59.5, 59, 59, 60, 60, 59, 60, 60, 60 |
| Time between two pictures, 95 of 100 are below | 33.3 ms, and 50.0 ms in the slow part | 16.7 ms |
| Time of the card as the system reports it, middle value (frames overlap in it) | 28 to 37 ms | 9 to 26 ms |
| Giving the orders to the card (processor) | 8.1 ms | 4.1 ms |
| Work of the card alone, one picture at a time | 10.8 ms | 9.7 ms |
| Work of the card alone in a picture of 64 x 36 points, so nearly corners only | 7.6 ms | 3.8 ms |
| Two pictures under way, no waiting for the screen | 61 a second | 70 a second |

First picture after the start: 2.5 to 3.6 s for reading models, then 0.4 to 0.7 s of drawing states, or several seconds when the system has not seen the program's shaders before.

## Memory (2 January 2027)

The match view in its window holds 1.85 GB after the start and 1.96 GB after several minutes, then no more: 974 MB of the card's memory, 603 MB copies of the pictures on the processor's side, about 250 MB for the rest. The 3.3 to 4 GB seen first came from the measuring mode without a window: nothing waited for the card there, so memory of finished pictures was never given back. That mode now waits. The copies of the pictures could go after they are handed to the card; that is a gain for later, not a fault.

## Left for later (register GR-1)

- The card is still busy for about nine tenths of the time, and light, crowd, grass and weather (G7, G9) are to come.
- Levels of detail: the files have coarser models for distance, and we always draw the finest (724,000 triangles for 22 players). The original's own rule for choosing them has to be read first; then it is a gain in fidelity as well.
- Shadows: what never moves is drawn into the sun's picture anew each time. The original's way is part of G7.
- Shaders are translated while the user waits for the first picture. A view that says so, or keeping the result, comes with the joining to the career.
- The match makes 54 pictures a second and the screen shows 60, so about every ninth is shown twice. A lead for how the original evens this out: its drawing code takes two recorded match frames and a share between them (0x14217F380).
- To repeat on a quiet machine.

Tools: `private-reference/gfx-scope/perf/` (`bench.cpp` times of each part without a window, `cmpv.cpp` equality of pictures, `perf2.sh` and `hud.py` the window with the system's own measurement).
