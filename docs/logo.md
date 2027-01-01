# Logo and icons

Spark Assembler, Spark Designer and Spark Vault are one family and share one design. `scripts/make_icons.py` draws everything here. It is a tool, and no part of the programs.

## Rules of the family

- **Name:** SPARK at 74% of the height, above the name of the program, aligned at the left. The letters are shapes, not a font. SPARK has a white spark in its A, the line below has none.
- **Gold**, from top to bottom: `#fff3b8`, `#ffd23f` at 30%, `#e9a90c` at 52%, `#ffdb5c` at 60%, `#c98a00`. The dark edge is `#0c1f66`.
- **Blue** behind it: `#2f5fe8` to `#1a3aae`. Small icons have plain `#2450cc`.
- **Icons:** a gold symbol with a dark edge and a white spark, on a square of 1024 with corners of 184. Below 56 pixels the lines are thicker and the spark has four rays.
- They keep their colors in every look, also in a dark window.

Our symbol is a clipboard: with steps for Spark Assembler as a whole, with a pencil for Author, with a check mark for Operator.

## Where they are

| Place | What |
| --- | --- |
| About window of Author, About screen and start screen of Operator, README | The lettered name, `packaging/icons/logo.svg` |
| Startup screen | The name and the symbol of the program, in the pictures that `scripts/make_startup_pictures.py` draws. See `docs/startup_screen.md` |
| Installer | `setup-side.bmp`: the clipboard above the name, and the two programs below |
| Windows, taskbar, Start menu, `.winst` files, browser page | The icons |

## Where the design comes from

The letters S, P, A, R, K, E and L, the spark, the gradients and the proportions are copied from `scripts/make_logo.py` in the repository of Spark3D, branch `claude/spark-designer`, commit `1c6752b4`. That repository is under the GPL-3.0. This file has the same owner as Spark Assembler, who allowed its use here. M and B, the clipboard and what is on it are our own. When the design changes there, change it here too.
