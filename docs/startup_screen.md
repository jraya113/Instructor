# Startup screen

Author and Operator show a picture with the logo and the version while they start, as Spark Designer and Spark Vault do. Each has its own: a gear unit in numbered steps for Author, and a torque wrench on a shaft support for Operator.

## What it does

- It is 820 x 480 in the middle of the screen, and smaller where the screen is small or upright.
- It stays for at least two seconds, in front of the window of the program. That window can be used already: nothing waits for the picture.
- It goes at once at a click, a touch, a key or the mouse wheel, and when the window closes.
- It goes at once when a dialog opens, so it never covers the question about work that was not saved.
- It does not appear with `--self-test`, in the preview that Author opens, or in `instructor_connect`, the helper for AI programs.
- Without the picture the program starts just as well.

`shared::StartupScreen` needs only Qt Gui, because Operator has no Qt Widgets. Android will show a picture of the system instead.

## The pictures

`scripts/make_startup_pictures.py` draws `apps/shared/startup/author.jpg` and `operator.jpg`. Change the script, not the files. It takes about a quarter of an hour, and with `--draft` a minute. The assemblies are in `scripts/startup_models.py`. They are our own designs, made only for this. Never use models of customers or of tool makers.

A picture has 1640 x 960 pixels, twice its size on the screen. Leave the area from 30 to 305 across and 300 to 340 down (in halves of its pixels) plain and dark: the program writes the version there.

The script uses CadQuery (Apache-2.0), Mitsuba 3 (BSD), Open Image Denoise (Apache-2.0) with pyoidn (MIT), and the font Inter (OFL). They are tools for the developers, and no part of the programs.

## Where the design comes from

The layout, the seam with the spark and the behavior follow the startup screen in the repository of Spark3D, branch `claude/startup-screen`, commit `efb3e63c`. That repository is under the GPL-3.0. Its startup screen has the same owner as Spark Assembler, who allowed the use of this code here. Parts of `startup_screen.cpp` and of its tests come from there. The pictures and the script that draws them are our own.
