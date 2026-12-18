# Hidamari
Hidamari is a small implementation of a certain falling-block game that aims to
be as official-guideline compliant as possible. You can play the game yourself,
or turn on the AI in the option menu and watch it play.

The AI does a depth-first search over every placement of the current and next
piece, and scores the results by three weighted heuristics: bumpiness,
aggregate column height, and holes. The weights for each AI skill level were
trained with particle swarm optimization, using the [apso](apso/README.md)
library included in this repository.

## Running in a container
If you'd rather not install anything but podman, `./podman.sh` builds an image
with everything below and runs it. It forwards your Wayland or X11 display, so
the graphical programs open a window as usual.

``` bash
./podman.sh                         # play the game
./podman.sh hidamari-pso 20 50      # train AI weights
./podman.sh apso-tool 50 1000       # apso example
./podman.sh apso-tool-vis 200       # apso visualizer
./podman.sh help                    # list the programs
```

## Building and running
Please make sure you have a C compiler, SDL2 library & headers, and SDL2_image
library & headers installed before compiling the project:

On Fedora you can run `sudo dnf install SDL2_image SDL2_image-devel SDL2 SDL2-devel`

Then run `make clean all` to build the `hidamari` binary. Run it from the root
of the repository, since it loads its tiles from `res/`.

### Controls
| Action                   | Key                          |
|--------------------------|------------------------------|
| move down                | s, j, down-arrow             |
| move left                | a, h, left-arrow             |
| move right               | d, l, right-arrow            |
| rotate clockwise         | e, i, x                      |
| rotate counter-clockwise | q, u, z, left-control        |
| hard drop                | space, return                |

### Menu
Move the highlighted selection with up/down (w, k, up-arrow and s, j,
down-arrow), and choose with space or return. The option menu turns the AI on
or off, and switches between its skill levels: POOR, NORMAL, SKILLED and
GODLIKE (the default). While the AI is on it plays for you. When the game ends
you are returned to the main menu.

## Training the AI
The trainer uses the apso library in `apso/`, and doesn't need SDL2:

``` bash
make hidamari-pso
./hidamari-pso <number of particles> <number of iterations>
```

It runs the swarm on 4 threads, starting from weights in [-1, 1]. A particle's
fitness is the number of lines the AI clears with its weights, with each game
stopped at 60000 lines. The best weights are printed when it finishes, in the
order bumpiness, height, holes. To use them, replace one of the skill levels'
weights in `hidamari_update()` in `hidamari.c`. Good weights make for long games,
so expect training to be slow.

## Use of AI
The original code was written between 2018 and 2022. In December 2026,
[Claude](https://claude.com/claude-code) was used to fix long-standing issues,
mostly memory bugs, and to make everything easy to run again. Those commits are
marked with a `Co-Authored-By: Claude` line.
