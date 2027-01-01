# The match in three dimensions: stages G0 to G2

Approved by the project owner on 2027-01-01 as a third development session with its own branch (`graphics`). Later stages (G3 materials and shaders, G4 the whole player, G5 kits, G6 stadium,
G7 light, G8 cameras, G9 grass, crowd, weather, picture effects) are planned but not approved.

Rules: SDL3 GPU behind plain scene data; original files through the layered file system; the match state is read, never changed; every approximation has a row in `docs/s1b-obligations.md` section 10.

| Stage | Delivers | Accepted when | State |
|---|---|---|---|
| G0 | Readers of models, packages and skeletons; archives inside archives; scene data without SDL types | every model of the game parses or is listed; `check_layers.py` passes | in work |
| G1, demonstration A | One player in an original kit, running original clips on an original pitch (`st048`) | joints of the drawn body within 1 mm of the engine's pose; 60 pictures a second; the user's test of 15 minutes | open |
| G2, demonstration B | The test view of 22 players with original bodies, kits, ball and goals | places and poses equal the match state; the match runs the same with the view on or off | open |

Time: begun 2027-01-01 22:31 (Melbourne).
