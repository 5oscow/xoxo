# xoxo

noughts and crosses against a bot, in your terminal. you only keep your last few marks, so it never ends in a draw (unless you want it to).

<img src="demo.gif" width="600" alt="losing a game of xoxo to the bot in the terminal" />

### usage

```bash
xoxo
```

pick a board (`3`, `4`, `6` or `8`) and a bot (`low`, `med` or `mad`):

```bash
xoxo 8 mad
```

it draws on your terminal's own background, light or dark.

arrow keys or the mouse to move, enter to play, ctrl c twice to exit. it will talk trash if you lose.

once you have all your marks down, your oldest one fades. it still holds its square, then vanishes when you place the next one.

| board | to win | marks you keep |
| --- | --- | --- |
| 3×3 | 3 in a row | 3 |
| 4×4 | 4 in a row | 6 |
| 6×6 | 5 in a row | 8 |
| 8×8 | 5 in a row | 10 |

want the classic rules? press `d`, or run `xoxo draws`. marks never vanish, and a full board is a draw. `xoxo nodraws` turns it back off.

it remembers your last board and bot in `~/.xoxo`.

### installation

you need a c compiler, on macos or linux:

```sh
git clone https://github.com/5oscow/xoxo && cd xoxo && make install
```

that puts `xoxo` in `~/.local/bin`. for somewhere else, use `make install PREFIX=/usr/local`.

it's one c file with no dependencies, and it never goes online.

## license

[mit](LICENSE)
