# Spark Assembler user manual {#start}

Spark Assembler turns a 3D model into work instructions for assembly. You put the steps in order, and say which parts, screws, tools and checks belong to each one. On the shop floor, people follow the steps beside the model, which shows how every part comes to its place.

It has three parts:

| Part | Who uses it | What it is for |
| --- | --- | --- |
| [Spark Assembler Author](#author) | The person who writes the instructions, on a desktop computer | Open a model, write steps, add tools, pictures, drawings and checklists, publish |
| [Spark Assembler Operator](#operator) | The person who builds, on a tablet or a computer at the bench | Follow the steps, answer checklists, report problems |
| [The browser page](#browser) | Anyone with a phone, tablet, computer or TV | Follow the steps without installing anything |

This manual is for version 2027.1.1. See [what is new](#whats-new) in it. It is an early test version, so keep a copy of your files.

New here? Go through [your first instruction](#first-instruction). If you build with an instruction that someone else wrote, go to [Follow an instruction in Operator](#operator).

**Find help while you work:** press **F1** in Author, or tap **Help** in Operator. The contents are at the left. In Author, there is a search field above them.

## Getting started {#getting-started}

Install Spark Assembler, write a small instruction, and see it as an operator does. This takes about a quarter of an hour.

### Install and start {#install}

Spark Assembler runs on Windows 10 and 11, and on [Linux Mint](#install-linux). Both need 64-bit.

**On Windows,** you need no administrator rights.

1. Download the file that ends in `-setup.exe` from the [releases page](https://github.com/jraya113/Instructor/releases) and open it.
2. If Windows shows "Windows protected your PC", choose **More info** and then **Run anyway**. This appears because the programs are not signed yet.
3. Follow the steps.
4. Open the Start menu and type `Spark Assembler`. **Spark Assembler Author** and **Spark Assembler Operator** are the two programs, and **Spark Assembler sample** opens an example in Author. While a program starts, it shows a picture with its version for about two seconds. Click or tap anywhere to skip it.

A double-click on a `.winst` file opens it in Author.

**Without installing:** download the ZIP file instead. Right-click it and choose **Extract All** first, because the programs do not start from inside the ZIP file. Then open `SparkAssemblerAuthor.exe` or `SparkAssemblerOperator.exe`. The example is `samples\shaft_support.winst`.

**Remove it:** open **Installed apps** in the Windows settings. Your own files and settings stay.

There is no app for Android, iPhone or iPad. Phones and tablets with these systems use [the browser page](#browser).

### Install on Linux Mint {#install-linux}

You need the password of an administrator.

1. Download the file that ends in `-linux-mint-x64.deb` from the [releases page](https://github.com/jraya113/Instructor/releases).
2. Double-click it, and choose **Install Package**. Or open a terminal in the folder of the file and run `sudo apt install ./SparkAssembler-*-linux-mint-x64.deb`.
3. Open the menu and type `Spark Assembler`. You find both programs and the sample there, as on Windows.

A double-click on a `.winst` file opens it in Author. To get a newer version, install its file in the same way.

**Remove it:** right-click a program in the menu and choose **Uninstall**, or run `sudo apt remove spark-assembler`. Your own files and settings stay.

**What is different from Windows:** [videos from the camera](#camera) are WebM files instead of MP4. Author cannot take the open model from Alibre or Inventor, because these programs only run on Windows. Save the model as STEP there.

### System requirements {#computer}

The table is for both programs, on a desktop computer or a tablet with Windows or Linux Mint. [How sure these figures are](#computer-tests) says what was measured and what is an estimate.

| | Minimum | Recommended |
| --- | --- | --- |
| System | Windows 10, version 1809, 64-bit, or Linux Mint 21.3, 64-bit | Windows 11, 64-bit, or Linux Mint 22 or newer, 64-bit |
| Processor | Intel or AMD with 4 cores | 8 cores |
| Memory | 8 GB | 16 GB. For Author, 32 GB when a CAD program is open beside it, or with more than about 5,000 parts |
| Graphics | OpenGL 3.2. The graphics inside the processor are enough | For Author with more than about 1,000 parts, a separate graphics card with 4 GB |
| Storage | 5 GB free | An SSD with 20 GB free, for instructions with many videos |
| Screen | 1280 x 800 | 1920 x 1080 for Author |

Some features need more:

| For | You need |
| --- | --- |
| [Spoken commands](#voice) | A microphone, and a processor with AVX2. Nearly all have that since 2013 |
| [The browser page](#browser) | A phone, tablet, computer or TV with a current browser. A device without WebGL 2 shows pictures of the model instead of 3D |
| Sharing with other devices | A network in the shop, such as Wi-Fi. No internet is needed |
| [A camera](#camera) | A camera on the computer, or a phone in the same network |

Without OpenGL 3.2, the programs say that they cannot show 3D models. Macs and computers with an ARM processor are not supported yet. Other kinds of Linux have not been tried.

### How sure these figures are {#computer-tests}

**Measured:** the installed programs take about 860 MB, and the installer is a download of 325 MB. That is Trial 11 for Windows. On Linux Mint they take about 1,090 MB, and the download has 390 MB. The most memory that each program used, and about how long it took until the model was there:

| Model | Author | Operator, all parts on the screen |
| --- | --- | --- |
| 100 parts | 0.5 GB, 3 seconds | 0.4 GB, 2 seconds |
| 1,000 parts | 1.5 GB, 21 seconds | 0.8 GB, 20 seconds |
| 5,000 parts | 5.5 GB, 1 minute 43 seconds | 2.6 GB, 1 minute 36 seconds |

- These are instructions in `.winst` files. Author needed up to 1.8 GB and 33 seconds to open the model with 1,000 parts from a STEP file.
- Spoken commands take about 0.4 GB more while they are in use.
- The tests ran on Linux, with 4 cores of 2.3 GHz and without a graphics card, so the processor drew the picture too. The models were made for the test: half plates with holes, half screws. Real parts with many small faces need more.

**Needed by the programs:** 64-bit Windows or Linux, and OpenGL 3.2. Without AVX2, everything works except speech.

**Estimated:** the numbers of cores, the memory of the computer, the graphics card, the free storage and the screen. The system itself and other open programs need memory too, so the table has more than the programs alone use. Nobody has tried the minimum computer yet, and nothing was measured on Windows except the sizes of the files.

### Write your first instruction {#first-instruction}

This uses a model of your own. Any assembly with a few parts will do, for example a [STEP file](#open-models) from your CAD program.

1. Start **Spark Assembler Author**. Press **Ctrl+O** and choose the model. Its parts are listed at the left, under **Parts**.
2. At the right, under **Steps**, click **Add step**. Write a **Title**, such as "Place the base", and say what to do in **Instruction**.
3. Click the first part in the 3D view, or in the list at the left. Hold **Ctrl** in the list to choose several.
4. In the step, open the tab **Parts** and click **Add selected parts**.
5. Click **Add step** again, and give the next parts to the new step. Go on until every part is in a step.
6. In a step that has screws, open the tab **Fasteners** and click **Find in parts**. Fill in the torque.
7. Open the tab **Tools**, click **From library...** and choose the tool.
8. Click **Show the current step** in the bar at the top. The view now hides what later steps add. Go through the list of steps, and press **F5** to see the parts of a step arrive.
9. Press **Ctrl+S** and save. The file ends in `.winst`.
10. Press **F6** to [preview it](#preview). This is what the person at the bench sees. To hand it over, open the file in **Spark Assembler Operator** there.

![Author with the example. At the left the parts, in the center the 3D view, at the right the list of steps with the title, text and tabs of the current one.](images/author.png)

To look at a finished instruction first, open **Spark Assembler sample** from the Start menu.

### What is new {#whats-new}

New in 2027.1.1:

- **A new name:** the program is called Spark Assembler now. Until Trial 11 it was called Instructor. Your instructions, settings and records stay, and the setup replaces an installed Instructor. If you had pinned a program to the taskbar, pin it again. Windows may ask once more whether it may use the network.
- **New version numbers:** they have the year, the month and the build in that month. So 2027.1.1 is the first build of January 2027. It comes after Trial 11.
- **Linux Mint:** there is a [package for Linux Mint](#install-linux) now, with both programs.
- **System requirements:** the manual has the [minimum and the recommended computer](#computer).

New in Trial 11:

- **Work that was not saved:** after a crash or a power cut, Author [offers a copy of it](#recovery).
- **Measured values in the browser:** the page [asks for the value and shows its limits](#browser), instead of only a check box. Publish an instruction again to have this in its page.
- **Finish unit in the browser:** after the last step, this button takes back all ticks and answers for the next unit.

New in Trial 10:

- **Undo and Redo:** Author can [take back every change](#undo) of the instruction, also a step that was removed by mistake.
- **Title:** give the instruction a [title of its own](#save). Operator, browsers and the PDF show it.
- **Files with several models:** Author asks [which one you mean](#open-models), with the assembly first.
- **Hidden and see-through parts:** a step can [hide parts, or let operators look through them](#step-sight), such as a housing with the work inside.
- **Phases:** [group the steps](#phases) of a long instruction under names such as "Build the frame".
- **Names of parts:** mirrored parts and copies of a pattern are named after their part, and you can [rename every part](#rename).
- **Renamed parts:** in STEP and mesh files, a part that got another name [keeps its steps](#model-file) while its shape and place are the same.
- **Clear models:** parts are shaded with dark edges, and round and bending parts have an outline too, in Author, Operator, browsers and the PDF. So pale parts stand out from the background, and parts of one color from each other. Publish an instruction again to have the edges in its browser page.
- **Author:** **Home view** goes back to the first view, and a triple click selects the whole instruction of a step.
- **Operator:** warnings and cautions have a color and a heading, a drawing no longer takes the instruction away, and **Finish unit** says [where the record is](#records).

New in Trial 8:

- **Preview:** press **F6** in Author to see the step [as the operator will](#preview), without saving first.
- **Model file:** an instruction knows its model file, and Author tells you when [the model has changed](#model-file).

New in Trial 7:

- **This manual,** in Author under **Help** and in Operator behind the button **Help**.
- **Assembly fixtures:** mark the parts that only [hold or guide the product](#fixtures), so that no step adds them.

New in Trial 6:

- **AI writes the first draft:** an AI program such as Claude can take the model that is open in your CAD program and [draft the steps](#ai).
- **About Spark Assembler:** the [version and the open source software](#about) in both programs.
- **Newer files from Spark3D:** Spark Assembler reads what Spark3D saves since v0.8.0-review.14. That is parts in several versions, shapes that an assembly makes itself, unfolded sheet metal, instructions with media, and the texts of drawings in the DXF format.
- **Older files from Spark3D:** bolts and other parts that a pattern repeats were missing. They are shown now, except when the pattern leaves some copies out.

New in Trial 5: [cables that you draw](#cables), [plugs, stretching and connectors](#flexible), [colors and fonts](#look), [notes from operators](#feedback), and [pictures from a camera or a phone](#camera).

**Older versions:** Spark Assembler opens the files of all earlier versions. An earlier version refuses files with features that it does not know, and says so. Trial 7 and older lose the [link to the model file](#model-file) when they save, and Trial 3 also loses the colors and fonts of an instruction. Trial 8 and older lose the names that you gave to parts when a newer model is taken over later. They cannot open a file with [phases](#phases), with [parts that a step hides or makes see-through](#step-sight), or with a model that is not the main one of its Spark3D file.

## Write instructions in Author {#author}

This chapter goes through Author in the order in which you need it: open a model, plan the steps, and add what belongs to each one.

### The window {#author-window}

| Area | What it is for |
| --- | --- |
| Menus and bar at the top | Open, save, [undo](#undo), change the view, turn on the voice |
| **AI** (menu) | [Let an AI program write the first draft](#ai) |
| **Parts** (left) | All parts of the model as a tree. The tick shows or hides a part in Author. To hide it for operators, see [Hide parts in one step](#step-sight) |
| **Feedback** (left, second tab) | [Notes from operators](#feedback). The number is how many are open |
| 3D view (center) | The model. **Explode** below it pulls the parts apart |
| **Steps** (right) | The [title of the instruction](#save), the list of steps, and everything that belongs to the current one |
| **Flexible parts** and **Cables** (right, more tabs) | [Parts that bend](#flexible), and [cables that the model leaves out](#cables) |
| Status bar (bottom) | What happened last, and how many parts are not shown |

You can make the panels at the sides wider, drag them to another place, or pull them out of the window.

### Move around the model {#navigate}

| To do this | Do this |
| --- | --- |
| Turn | Drag with the left mouse button |
| Move | Drag with the middle button, or hold **Shift** and drag with the left one |
| Zoom | Turn the wheel, or drag with the right button |
| Roll | Hold **Ctrl** and drag with the left button |
| See everything | **Ctrl+0**, or **Fit view** in the bar |
| Go back to the first view | **Ctrl+Shift+0**, or **Home view** in the bar |
| Select a part | Click it |
| Hide the selected parts, only in Author | **Ctrl+H** |
| Show all parts again | **Ctrl+Shift+H** |
| Look inside | Move the slider **Explode** |

### Open a model or a project {#open-models}

Choose **File > Open...** or press **Ctrl+O**. A model starts a new instruction. A project, which ends in `.winst`, opens with its steps.

| From | Files | Good to know |
| --- | --- | --- |
| Spark3D | `.SPARK` | Parts, assemblies, drawings and presentations. A presentation brings its steps |
| Alibre Design | `.AD_PRT`, `.AD_ASM` | Colors do not come through. For an assembly, the files of the parts have to be in the same folder |
| Autodesk Inventor | `.ipt` | Parts only. Save an assembly as STEP in Inventor first, and choose AP214 there |
| Any CAD program | `.step`, `.stp`, `.iges`, `.igs`, `.brep`, `.brp` | STEP is the best choice. It keeps the assembly, names and colors |
| Meshes | `.stl`, `.3mf`, `.obj`, `.ply`, `.gltf`, `.glb`, `.fbx` | A file that does not say its unit, such as STL, is read in millimeters |

Large models take a while. The status bar says when the file is read.

**"Which model?":** a file from Spark3D can hold several models, for example a layout and the assembly that was made from it. Author lists them, with the assemblies first. Choose the one that the instruction is for. Operator and AI programs do not ask. They open the first one and name the others.

**"Not everything is shown":** Author names the parts that it could not read, for example because their file is missing. Everyone who builds from the instruction gets this hint too. Correct the model, or save it as STEP in the CAD program, and open it again.

### Let AI write the first draft {#ai}

An AI program such as Claude can take the model that is open in your CAD program, look at it in Author, and write the first steps. You check and correct them. It uses the Model Context Protocol (MCP), which many AI programs know.

**Before you use it:** Spark Assembler sends nothing to the internet, but the AI program does. Names of parts, sizes, pictures of the model and the texts of the steps go to the company that makes it. Do not use it with models that may not leave your company.

**Set it up:**

1. In Author, choose **AI > Connect an AI program...** and click **Turn on**. To save this step the next time, tick **Turn it on when Author starts**.
2. Do this once: click **Add to the Claude desktop app...** and confirm it in Claude. Claude warns that the extension is not from its directory. For Claude Code, click **Copy** and run the command. Other AI programs need only the path at the end of that command.

If you did step 2 in an earlier version, when the program was called Instructor, the connection still works. In the Claude desktop app, click **Add to the Claude desktop app...** again to see the new name there. In Claude Code, leave it as it is, because the command would add a second connection.

![The window that connects an AI program, with the three steps, the list of what it did, and the button that takes back its last change.](images/ai.png)

**Use it:**

1. Open the model in the CAD program, and save it. Leave Author open.
2. Ask the AI program, for example: "Get the model from Spark3D into Spark Assembler and write the first steps."
3. Watch the steps appear in Author. **What it did** lists each thing. Then go through every step yourself.

| CAD program | What to do | State |
| --- | --- | --- |
| Spark3D | Turn on its own AI connection under **Manage > AI Assistant**, and save the model | Worked on Linux with Spark3D v0.8.0-review.14 and an assembly of 7 parts. On Windows it was only tried with a stand-in for Spark3D |
| Alibre Design | Leave the model open. Windows only | Not tried with the real program yet |
| Autodesk Inventor | Leave the part or assembly open. Windows only | Not tried with the real program yet |
| Any other | Save the model as STEP, and tell the AI program where the file is | Works like **File > Open...** |

Nobody has tried the connection with Claude itself yet, only with test programs. If the direct way does not work, use a STEP file. It works with every CAD program. Nothing is changed in the CAD program.

**Check everything it wrote.** An AI program can be wrong. It is told not to make up a torque, an adhesive or another value that the model does not show, and to name what is missing. But only you know how the product is really built. Look above all at the order of the steps, the torques, the tools and the warnings.

- It can group the steps into [phases](#phases).
- It sees which parts are [assembly fixtures](#fixtures), and cannot put them into a step. If the name of another part has "fixture" or "jig" in it, it is told to ask you, and to mark the part only after your yes.
- **Take back its last change** undoes one change. It no longer works after you have changed the instruction by hand. [Undo](#undo) still works then, and goes back through your changes first.
- **Only look, change nothing** lets it read the instruction and see the model, but not write.
- It never closes an instruction with changes that are not saved, and it replaces a file only when you said so.
- The status bar shows **AI connection on** while it is on. Only programs on this computer can use it.

### Save, and files that others use {#save}

**Ctrl+S** saves the project. Everything is inside the one `.winst` file: the model, the steps, pictures, videos and drawings. So you can copy it to a tablet or send it to someone, and nothing is missing.

- **The file is read-only,** as copies from a vault often are: the title of the window says so, and Author offers **Save as...**. It suggests your documents folder.
- **"The file has changed":** someone else saved it while you had it open. **Save as...** keeps both versions. **Save over it** removes what the other person changed.

**The title:** write the name of the instruction in **Title of the instruction**, above the steps. Everyone sees it: the operators, the browsers, the PDF and the title of the window. While the field is empty, the instruction has the name of its file.

### After a crash or a power cut {#recovery}

Author keeps a copy of your changes while they are not saved. The copy is at most a few seconds old, or up to two minutes with a very large instruction. If Author ends without asking you, it offers this copy at the next start:

- **Open the copy** brings your work back, with the same file name as before. Press **Ctrl+S** to keep it. Your file stays as it is until then.
- **Ask me next time** leaves the copy where it is.
- **Delete the copy** removes it for good.

If someone else changed the file since, the question says so, and Author asks again before it saves over it. The copy is on this computer only, in your own user folder. It goes away when you save, or when you close Author and choose to discard the changes.

You still have to save: nobody else sees your changes before that, and the list for **Undo** is not in the copy.

### Undo and redo {#undo}

**Ctrl+Z** takes back the last change, and **Ctrl+Y** or **Ctrl+Shift+Z** brings it back. Both are also in the bar and in the menu **Edit**, which says what comes next, such as **Undo: removed step 3**. Author goes to the step where the change was.

- It covers everything that is saved in the instruction: steps, phases, texts, parts, which of them a step hides, tools, checks, pictures, checklists, stations, colors, fixtures, names of parts, cables and bending. It also covers a [newer model](#model-file) that you took over, and what an AI program changed.
- You can go back 200 changes. What you type without a pause counts as one.
- It still works after you save. The list begins again when you open an instruction.
- While you write in a cell of a table, such as the name of a tool, **Ctrl+Z** first takes back what you typed there. The same goes for an answer to an operator.
- After you undo something and then change something else, you can no longer redo.

Not covered: the checklists for shifts, gages and records of the shop, answers to operators, and the ticks that hide parts only in Author.

### When the model changes {#model-file}

An instruction has its own copy of the model, and remembers which file it came from. When you open the instruction, Author compares the two. If someone changed the assembly since, a window names the parts that are new, gone, have another shape, or are in another place.

![The window after an assembly has changed](images/model-changed.png)

- **Take over the new model** puts it into the instruction. Your steps, texts and pictures stay as they are. Go through the steps afterwards: new parts are in no step yet, and a step can have a part that is gone. Then save.
- **Not now** leaves the instruction as it was. The status bar keeps saying **The model file has changed**.

Another file name, a new revision or another part color is no change here, because nobody builds differently for it.

**File > Compare with the model file** compares at any time, for example after you saved the assembly in your CAD program.

**The file is somewhere else now?** The status bar says that it is not where it was. The instruction works without it. Choose the file with **File > Choose the model file...**. This also gives a link to instructions from Trial 7 and before, which have none.

**Good to know:** in STEP and mesh files, a part that got another name keeps its steps while it has the same shape in the same place. If its name and its shape or place change at once, it counts as one that is gone and one that is new. Mirrored parts and copies of a pattern from Spark3D, which get better names there, are found in most of these cases too. A model that an AI program fetched from Alibre or Inventor has no link, because it came in a temporary file. Choose the model file yourself there.

**Spark Vault:** store the assembly and the instruction in the same vault, and keep them where they are to each other. Spark Vault itself does not show the link yet.

### Plan the steps {#steps}

| To do this | Do this |
| --- | --- |
| Add a step | Click **Add step**. It comes behind the current one |
| Change the order | Drag the step in the list, or use **Up** and **Down** |
| Remove a step | Click **Remove**. Its parts are then in no step |
| Group the steps | Click **Add phase**. See [phases](#phases) |
| See the model as it is in a step | Turn on **Show the current step** |
| Play how the parts arrive | Press **F5**, or click **Play step** |

Write the **Title** as a short order, such as "Fasten the bearing". It is what people see in the list and at the bottom of the screen. In **Instruction**, say what to do and what to look out for, one action in each sentence.

The tabs below hold everything else. The number on a tab says how much is in it.

### Group the steps into phases {#phases}

A long instruction is easier to follow in parts, such as "Build the frame", "Mount the motor" and "Final check". Such a part is a phase. Without phases, an instruction works as before.

1. Click the first step of the phase in the list.
2. Click **Add phase**. The name of the phase appears above the step. Type it, and press **Enter**.
3. Do the same at the first step of the next phase.

![The list of steps in Author with two phases.](images/phases.png)

A phase goes on until the next one begins. Steps above the first phase belong to none.

| To do this | Do this |
| --- | --- |
| Put a step into another phase | Drag it below the name of that phase, or use **Up** and **Down** |
| Change the name | Double-click it |
| Move a whole phase | Drag its name, or click it and use **Up** and **Down**. Its steps come along |
| Remove a phase, but not its steps | Click its name, then **Remove**. Its steps join the phase above |
| Plan the phases before the steps | Click the name of a phase, then **Add phase** for an empty one behind it, or **Add step** for a step in it |

The numbers of the steps go on through all phases. The names are in the list of steps in Operator and in the browser, with the number of the current step, and in the PDF. Phases without steps are only shown in Author.

**With stations:** a phase can have steps of [several stations](#stations). Each station sees only the phases in which it has something to do.

### Parts of a step {#step-parts}

1. Select the parts in the 3D view or in the list at the left.
2. In the tab **Parts**, click **Add selected parts**.

A part is added in one step only. If you add it to another step, it moves there.

**From where a part comes:** Author looks for a side where nothing is in the way. If you want another one, select the part in the tab and choose under **Comes**: from above, below, the front, the back, the left or the right, or without moving. The step plays at once, so that you see the result.

### Hide parts in one step {#step-sight}

Work inside a housing cannot be seen from outside. So a step can hide parts that are in the way, or make them see-through. All other steps show them as before.

1. Choose the step, and select the parts in the list **Parts** or in the 3D view.
2. Right-click them in the list and open **In this step**, or open it in the menu **View**.
3. Choose **Make see-through** or **Hide**. **Show normally** takes it back.

![The menu In this step with its three choices, and a step with a see-through housing.](images/step-sight.png)

- **See-through is often better,** because operators still see where the work is. A click on a part inside then selects that part, and not the one in front of it.
- **The list Parts** shows in gray what the current step hides or makes see-through.
- **Everyone sees the same:** Operator, browsers, the [preview](#preview), the PDF and the picture of a step.
- **Nobody takes a hidden part for a missing one.** Below the instruction, operators read "In place, but not shown in this step" and the names of the parts.
- **New parts stay visible.** A step cannot hide a part that it adds, but it can make it see-through.

The ticks in the list **Parts** and **Hide selected parts** are something else. They only change what you see in Author, in all steps, and are not saved.

### Names of parts {#rename}

Operators read the names of the parts, so names such as "Part 17" do not help them. Select the part or the assembly and press **F2**, or choose **Edit > Rename part...**. In the list **Parts**, the right mouse button has the same command.

The new name is only in this instruction. The model file stays as it is, and the steps keep the part. The name also stays when you [take over a new version of the model](#model-file). A cable that you drew gets its name in the panel **Cables**.

In STEP files, Spark3D calls a mirrored part "Mirror1", and the copies of a pattern after the pattern. Spark Assembler looks for the part with the same shape and calls them after that, such as "Bracket (mirrored)" or "Screw:2". When no part has this shape, or several different ones do, the name of the file stays.

### Assembly fixtures {#fixtures}

A fixture holds or guides the parts while you build, but it is no part of the product. If the model has one, mark it. Then Spark Assembler does not take it for a part that a step adds.

1. Select the part or the assembly in the list **Parts**.
2. Right-click it and choose **Assembly fixture**, or choose it in the menu **View**.

![The list of parts with a base plate that is marked as an assembly fixture, in italics and with the word fixture behind its name.](images/fixtures.png)

The list then shows it in italics, with "(fixture)" behind its name. Choose **Assembly fixture** again to make it a normal part. It is in no step then, so add it to the step that puts it on.

- **It stays in one piece.** Everything inside a fixture belongs to it.
- **It is always there,** from the first step to the last. A fixture cannot be taken away after a certain step yet.
- **No step adds it.** Marking it takes it out of the steps that added it, and **Add selected parts** leaves it out.
- **It stays in place** when you pull the model apart with **Explode**, and new parts arrive from a side where it is not in the way.
- **Its screws do not count.** **Find in parts** leaves them out.
- **Everyone sees its name:** in the first step in Operator and in browsers, and at the beginning of the PDF.

Trial 6 and older cannot open a file with fixtures. They say that it needs a newer version.

### Fasteners {#fasteners}

The tab **Fasteners** lists screws, nuts, washers and the like, with their **Size**, **Torque** and **Count**. Double-click a cell to change it.

- **Find in parts** adds what it finds among the parts of this step. It goes by their names, such as "screw", "bolt", "nut", "washer", "rivet" or "SHCS". It cannot know the torque, so fill that in.
- **Add** makes an empty row, for example for a screw that is not in the model.

### Tools {#tools}

The tab **Tools** lists what the operator has to pick up, with the **Setting**, such as 25 Nm, and the **Count**.

**From library...** opens a library of 577 common hand tools. Choose the tool at the left and its size above the picture, and click **Add to step**.

![The library of tools: the kinds at the left, the size at the top right, and a picture of a hex key.](images/tool-library.png)

| Kind | Sizes |
| --- | --- |
| Hex keys, hex bits, combination wrenches | Metric and inch |
| TX bits | TX10 to TX40 |
| Screwdrivers | Slotted and cross-head |
| Sockets, also deep and for impact wrenches | For drives of 1/4, 3/8, 1/2 and 3/4 inch. Metric 4 to 50 mm, inch 5/32 to 2 |
| Torque wrenches | 5 to 25, 20 to 100 and 40 to 200 Nm |
| Ratchets, hammers | For the same drives. Hammers with 300 and 500 g |

- **In 3D:** a key, bit, wrench or socket is also shown on the screw, when the step adds a screw of that size and the model has its recess or its head.
- **Torque:** a torque wrench takes its setting from the first fastener of the step that has a torque.
- **Your own tools:** click **Add tool** and type the name. **Picture...** gives it a photo.

### Notes and checks {#checks}

The tab **Checks** has short lines that stand out on the screen. Choose the **Kind**:

| Kind | For |
| --- | --- |
| **Info** | Something good to know |
| **Caution** | Something that could damage the product |
| **Warning** | Something that could hurt a person |
| **Check** | Something to confirm. The operator has to tick it before the next step |

A check can ask for more than a tick. Select it and click **Asks for...** to ask for a number with limits, a text, or a gage. The [questions of a checklist](#question) work the same way. The answer is kept in the [records](#records).

In Operator, in browsers and in the PDF, a warning is red and a caution is amber, each with its word above it. Operator opens the instruction by itself when a step has a warning, so that nobody misses it.

### Pictures, videos and sounds {#media}

Use the tab **Media** of the step.

| Button | What it does |
| --- | --- |
| **Add file...** | Adds pictures, videos, sounds and drawings from the disk |
| **Picture of view** | Takes the 3D view as it is now |
| **Record** | Records your voice from the microphone, up to 30 minutes. Click again to stop |
| **Play** or **Show...** | Plays the sound, or opens the picture, video or drawing |
| **Export...** | Saves the file on the disk. A recording can also become a WAV file |
| **Remove** | Takes it out of the step |
| **Add drawing...** | Adds a [drawing](#drawings) |
| **Camera...**, **From phone...** | Takes [new pictures and videos](#camera) |

Double-click a caption to change it.

- **Sizes:** a picture can have 50 MB, a drawing 100 MB, a video or sound 500 MB.
- **Videos:** MP4 with H.264 plays nearly everywhere. WebM plays in current browsers, on iPhones and iPads since iOS 17.4. MKV, AVI and WMV play in Author and Operator, but not in most browsers. Author names such clips when you publish.

### Take pictures with a camera or a phone {#camera}

**With a camera of this computer:** click **Camera...**. The window shows what the camera sees. Click **Take picture** or **Record video** as often as you like, and everything goes to the current step. A video can take up to 10 minutes. It becomes an MP4 file on Windows, and a WebM file on Linux. Turn off **Videos with sound** to record without the microphone. The camera is on only while the window is open.

**With a phone:** nothing has to be installed on it.

1. Click **From phone...**. Windows may ask about its firewall. The phone only reaches Author when you allow private networks.
2. Scan the code with the camera of the phone. The phone has to be in the same network, for example the same Wi-Fi.
3. On the phone, tap **Take a picture**, **Take a video** or **Choose from this phone**. The step can be chosen there too, so you can walk along the line and fill several steps.

Each file arrives in its step at once. It ends when you close the window. If a video from an iPhone does not play in browsers, set **Settings > Camera > Formats > Most Compatible** on the phone.

### Drawings {#drawings}

A drawing is shown beside the model, so that people see both.

1. In the tab **Media**, click **Add drawing...** and choose a PDF, DXF, SVG or picture.
2. Select it and click **Show...**. Turn the pages with **Previous page** and **Next page**.
3. Tick **The step begins with this page** on the page that matters in this step.

DWG files cannot be read. Save them as DXF or PDF in the CAD program.

### Divide the work between stations {#stations}

Do this when several stations or people build the product together. Without stations, everyone sees all steps.

1. Click **Stations...** above the steps.
2. Click **Add station** for each workstation. If two people work at one station at the same time, click **Add place** for each of them, such as "Left side". Double-click a name to change it. Close the window.
3. In each step, choose under **Who** where it is done. **Everyone** shows the step at all stations.
4. If a step has to wait for a step of someone else, open the menu **Waits for no other step** beside it and tick that step. Only earlier steps can be chosen.

![The window for stations with two stations and their places.](images/stations.png)

Operator and the browser page ask **Where do you work?** and then show only the steps of that place. The devices do not tell each other what is finished. So a step that waits shows what it waits for, and the operator confirms that it is done.

### Parts that bend {#flexible}

Cables, hoses, insulation, seals and plugs change their shape while they are installed. The model has them in their final shape only. In the panel **Flexible parts**, you add the shapes before that.

1. Select one part, and choose its **Kind**.
2. Go to the step that installs it. Click **Add shape** and choose one, such as **Coiled**.
3. Select the shape in the list. Its points appear in the 3D view. Drag them. Hold **Shift** to move the whole shape.
4. Add **As in the model** as the last shape, so that the part ends in its place. The list shows it as **Installed**.
5. Press **F5** to play it.

![A cable with the points of a shape in the 3D view, and the panel for flexible parts at the right.](images/flexible.png)

| Kind | Shapes to begin with |
| --- | --- |
| **Cable, hose or tube** | Straight, coiled, stretched, first half in place |
| **Sheet, such as insulation** | Flat, rolled, stretched, first half in place |
| **Seal or gasket** | Not squeezed, stretched, and first half in place if it is not a ring |
| **Plug or grommet** | None. It gets narrow by itself while it goes through its hole |

All but plugs also have **As in the model, to change**, which is a good start for a shape of your own.

| Setting | What it does |
| --- | --- |
| **Smallest radius** | The tightest bend that is allowed. Author warns when a shape is bent more |
| **Straight along** | For a sheet: the direction that stays straight when it rolls. For a plug, it is called **Axis** |
| **Height** | For a seal: 130 % is one that is not squeezed yet |
| **Length** | 120 % is a part that is stretched by a fifth. It gets thinner too |
| **Led by** | Which place of the part leads the movement: the start, the middle or the end |
| **Connectors** | For a cable: the stiff parts at its ends, such as plugs, that move and turn with it |
| **Add point**, **Remove point** | More points allow finer shapes |

A shape stays until a later step changes it. So you can plug in one end of a cable now and the other two steps later.

**An O-ring over a shaft:** add **Stretched** and move all of it to the end of the shaft with **Shift**. Add **The same as the selected one** and move that to the groove. End with **As in the model**.

Author shows a movement that you planned. It does not calculate forces, and does not check whether the part touches others on its way.

**What cannot bend:** a cable with branches in one body, a sheet that bends in two directions at once, and rubber that gets wider, such as a sleeve over a pipe.

### Draw cables that the model leaves out {#cables}

1. Open the panel **Cables** and click **New cable**.
2. Click on the model where the cable begins, and then along its way. It lies on the surface where you click.
3. Click **Stop drawing**.
4. Set **Thickness** and **Color**. Double-click the name to change it.
5. To correct the way, drag the points. Hold **Shift** to move the whole cable. **Add point** puts one halfway to the next.

![The panel for cables beside a cable that was drawn on the model.](images/cables.png)

The cable is now a part like all others. Select it and add it to a step. In [Flexible parts](#flexible) it can get other shapes, such as a coil. The panel shows its **Length**, which tells you how much cable to cut.

### Colors and fonts {#look}

Three things can have a look of their own. None of them changes the steps.

| What | Where | Who sees it |
| --- | --- | --- |
| The instruction | **View > Look of this instruction...** | Everyone, in Operator, browsers and the PDF |
| Author | **View > Look of Author...** | Only you, on this computer |
| Operator | **Display** in Operator | Everyone who uses that device |

For an instruction, begin with one of the ready looks: Light, Dark, High contrast, Green or Warm. Then change the colors, the font and the **Text size** as you like. The example shows the result, and Author says when something is hard to read. Tick **New instructions begin with this look too** to use your company's colors every time.

![The window for the look of an instruction with its preview.](images/look.png)

Warnings and cautions keep their colors, because these have a meaning. Paper stays white. Choose a common font: a device that does not have it shows its own one.

### Preview what operators will see {#preview}

Click **Preview** in the bar at the top, or press **F6**. Operator opens in a window of its own, at the step that you have open. It shows the instruction as it is now, also what you have not saved.

![The preview: Operator with the sign Preview at the top left.](images/preview.png)

- After a change, or to look at another step, press **F6** again in Author. The same window then shows the new state.
- Everything works as on the shop floor: the movement of the parts, pictures, videos, drawings, checks, and the [checklists for each unit](#unit-checklists). To go on past a check without ticking it, choose the next step in Author and press **F6**.
- The preview acts as if all steps before were done. The checklists before the work appear when you preview the first step. **Back to the steps** leaves them.
- When the work is [divided between stations](#stations), the preview begins with all steps. Click **All steps** at the top to see what one station gets.
- Nothing is recorded. Answers do not reach the shop folder, and **Report a problem** is not there. The checklists for shifts are not shown, because they belong to the shop and not to the instruction.
- The colors and fonts are those of the instruction. A tablet where someone chose others under **Display** looks different.

The preview closes when you close Author. For the look in a browser, [publish the instruction](#publish).

## Give the instruction to others {#give}

| How | Best for | What works there |
| --- | --- | --- |
| [Copy the `.winst` file](#give-file) | Tablets and computers with Operator | Everything |
| [Share on the network](#share) | Phones, tablets and TVs in the shop | All steps in a browser, and notes to you if you allow them |
| [Publish as a folder](#publish) | A web server of the company, a USB stick, a computer beside a TV | All steps in a browser |
| [Publish as one file](#publish) | Android tablets without a network | All steps in a browser |
| [PDF or picture](#pdf) | Paper, e-mail | Text, pictures and drawings |

### Copy the file for Operator {#give-file}

Put the `.winst` file in a folder that the tablets can reach, or copy it to each tablet. Make that folder read-only for operators if nobody else should change it. Operator never changes the file.

After a change, give out the new file. Operator does not look for newer versions by itself.

### Share on the network {#share}

1. Choose **File > Publish for browsers > Share on the network...**.
2. Under **Network**, choose the network that the devices are in.
3. Tick **Operators can report problems from their browsers** if you want [notes](#feedback). This needs a shop folder.
4. Click **Share**. If Windows asks about its firewall, allow private networks.
5. Scan the code with the devices, or use **Copy address**.

- Sharing ends when you close the window, and the computer has to stay on.
- Devices get the instruction as it was when you started. After a change, stop and share again.
- The address has a code that is new each time. Everyone who has the address can read the instruction.
- It only works in private networks. Nothing goes to the internet. But the connection is not encrypted, so someone who records the traffic of your network could read it.

### Publish as a folder or one file {#publish}

Choose **File > Publish for browsers**:

- **As a folder...** writes a folder with the page and all its files. Copy the whole folder and open `index.html` in it.
- **As one file, for Android tablets...** writes one `.html` file with everything inside. Long videos make it very large.

Both work without internet. The model in them has shapes to look at and the names of the parts, but no exact CAD data. Author tells you when it made a large model simpler, and which clips many browsers cannot play. Of a drawing with more than 30 pages, browsers get only the pages that a step begins with.

### PDF and pictures {#pdf}

**File > Export as PDF...** begins with an overview of the tools, fasteners and steps with their [phases](#phases). Then each step has a page with the model, the text, the limits of its checks, and a list of its new parts. These parts are blue in the picture. The drawings are at the end. Author asks for two things first:

- **Paper:** A4 or Letter. Author remembers it.
- **Model:** **As Operator opens it** shows all steps from the front, right and top. **As the 3D view shows it now** takes over how you turned and zoomed the model, how far it is moved apart, and which parts you hid.

Two more commands in the menu **File** save pictures. Both show the model as the 3D view has it now:

- **Save step as picture...** saves the page of the current step.
- **Save picture of the view...** saves only the 3D view.

The PDF and the pictures have the [title of the instruction](#save), or the name of its file when it has none.

[Checklists](#checklists) are not in the PDF yet.

## Checklists, gages and notes in the shop {#shop}

All of this is optional. Use it when the shop has to prove that a check was done, or when operators should be able to write to you.

### The shop folder {#shop-folder}

The shop folder is a folder on the network that all devices of a shop can reach. It holds the checklists for shifts, the list of gages, the records and the notes from operators. You need it for these four things only.

1. Make a folder on a network drive. Everyone who uses Operator needs the right to write there.
2. In Author, choose **Checklists > Shifts, gages and records...** and click **Shop folder...**.
3. In Operator, tap **Shop folder** and choose the same folder, once on each device.

If the network fails, Operator goes on with its last copy of the checklists and gages. New records and notes wait on the device and are sent later.

Records have the names of people. Think about who may read this folder.

### Which checklists there are {#checklists}

All checklists are optional.

| Checklist | When it opens | Where you set it up |
| --- | --- | --- |
| Start of a shift | When the first instruction of the shift is opened | [Shifts, gages and records](#shifts) |
| Before each unit | Before the first step | [Checklists of the instruction](#unit-checklists) |
| Checks in a step | In the step | The tab [Checks](#checks) |
| After the last step of each unit | When the operator taps **Finish unit** | [Checklists of the instruction](#unit-checklists) |
| End of a shift | When the operator taps **End shift** | [Shifts, gages and records](#shifts) |

The standard checklists are a start. Check them against the safety and quality rules of your company.

### Checklists for each unit {#unit-checklists}

Choose **Checklists > Checklists of this instruction...**.

- The two ticks at the top say whether Operator asks for the checklists of the [shift](#shifts) with this instruction.
- **Add** makes a checklist for each unit: the standard one before the job, the standard final inspection, or an empty one.
- **Opens** says when, and **Where** at which stations.
- **Add question...**, **Change...**, **Remove**, **Up** and **Down** change the list of questions.

![The window for the checklists of an instruction with the final inspection.](images/checklists.png)

The first question that asks for a text is the serial number of the unit. With it, you find the unit in the records.

### Questions {#question}

| Field | What it is for |
| --- | --- |
| **Group** | A heading for several questions, such as "Put away". Can stay empty |
| **Question** | What has to be so, such as "The bench is clean" |
| **Answer** | The kind of answer, see below |
| **Stops the work when it is not OK** | With a tick, the operator has to correct it, or a lead releases it with a name and a reason. Without it, the operator writes what is wrong and goes on |

| Answer | What the operator does |
| --- | --- |
| **OK or not OK** | Taps one of two buttons |
| **Number** | Types a measured value. Set **Lowest value**, **Highest value** and **Unit**, and the **Gage** if you like. Outside of the limits is not OK |
| **Text, such as a serial number** | Types it |
| **Gage is here and calibrated** | Confirms that the gage is there. If its calibration is overdue, it is not OK, whatever the operator taps |
| **Each tool of the instruction** | Confirms each tool. You do not have to list them |

### Checklists for shifts {#shifts}

Choose **Checklists > Shifts, gages and records...** and the tab **Checklists of a shift**. Without a checklist of your own, Operator uses the standard one for the start and the end. To change one, click **Add** and choose the standard one as your copy. If you want none, add an empty one.

A shift begins when its first checklist is finished, and ends with **End shift** in Operator. If nobody ends it, it is over after 16 hours. The note at the end of a shift is shown at the start of the next one.

### Gages and calibration {#gages}

The tab **Gages** lists the gages and torque wrenches of the shop, with the ID that is written on each one, its name and the date when its calibration is due.

![The list of gages with their dates and states.](images/gages.png)

| Today | Meaning |
| --- | --- |
| **Ready** | It can be used |
| **Due soon** | It can be used. The calibration is due within 7 days |
| **Overdue** | The date has passed. Operator does not accept it |
| **Out of use** | You took it out of use. Operator does not accept it |

A gage can be used up to and including the day that it is due. Operator also refuses gages that are not in the list. If the list is empty, it only asks to look at the label.

The list is the file `gages.csv` in the shop folder, with the columns `id`, `name`, `due` and `status`. You can also write it with a spreadsheet or your calibration software. Dates look like `2027-04-30`.

### Records {#records}

Every finished checklist leaves a record with all answers, measurements, gages and names, the station, the unit and the time. Spark Assembler never changes a record.

In the tab **Records**, type a date, unit, gage, station or name to find records. When a gage turns out to be wrong, search for its ID to find every unit that was measured with it. **Export for a spreadsheet...** saves what was found as a CSV file.

After **Finish unit**, Operator says whether a record was made and where it is: in the shop folder, or on the device until the shop folder can be reached. Without a checklist or a measurement there is nothing to record, and it says that too.

Names are typed without a password. So a record shows who said that they did a check, but it does not prove it.

### Notes from operators {#feedback}

Operators can report a problem on the step where they find it, with a picture of their screen on which they circle what they mean. You see their notes in the panel **Feedback** at the left. Author looks for new ones every minute. This needs the [shop folder](#shop-folder).

1. Click a note. Author goes to its step, and shows the text and the picture. Click the picture to see it large.
2. Correct the instruction, save it and give it out again.
3. Write an answer if you like, and click **Done**. Click **Leave as it is** if you change nothing. **Open again** takes that back.

![The panel with notes from operators, the picture of the screen with a circle, and the answer.](images/feedback.png)

The operator sees your answer on the step for 7 days. **All instructions** also shows the notes about other instructions.

A note belongs to its instruction by the title, or by the name of the model while there is no title. Two instructions with the same one share their notes. If you change a title, the notes with the title before are under **All instructions**.

## Follow an instruction in Operator {#operator}

Operator is made for tablets, with large buttons that also work with gloves. It works with a mouse too.

![Operator with a step of the example: the list of steps at the left, the model in the center, the instruction at the right, and large buttons at the bottom.](images/operator.png)

### Open and go through the steps {#operator-steps}

1. Tap **Open** at the top left and choose the instruction. Later, this button shows its title, and opens another one.
2. A 3D model opens too. If it has no steps, Operator shows its parts one after the other.
3. If it asks **Where do you work?**, tap your place. **All steps** shows everything. To change it, tap the name of your place at the top.
4. Do the step, and tap **Next**. The parts of the next step fly to their places. **Previous** goes back.
5. After the last step, tap **Finish unit**. A green box says whether [a record was saved, and where](#records). Then begin with the next one.

| To do this | Do this |
| --- | --- |
| Go to any step | Tap it in the list at the left. **Steps** shows and hides the list. The names between the steps are [phases](#phases) |
| Go to the next step without the button | Swipe to the left on the bar at the bottom |
| See the instruction | Tap **Instruction** at the top right |
| See a drawing | Tap **Drawing** at the top right. The instruction stays below it. On a small screen, there is room for only one of them |
| Let it go through the steps by itself | Tap **Play**, and **Stop** to end |
| See a picture or tool larger | Tap it. Tap again to close it |
| Play a video or a sound | Tap **Watch** or **Listen** in the instruction |

**When a part seems to be missing:** a step can hide parts that would cover the work. The instruction then says "In place, but not shown in this step" with their names. Leave these parts where they are.

**When it does not go on:** if the step has checks, tick them first. If it says **Wait until this is finished**, ask whether that work is done, and tap **It is finished**.

The ticks are only for this unit. They are gone when you close Operator.

### Move the model {#operator-view}

| To do this | With fingers | With a mouse |
| --- | --- | --- |
| Turn | Drag with one finger | Drag with the left button |
| Move | Drag with two fingers | Not possible |
| Zoom | Pull two fingers apart or together | Turn the wheel |
| See everything | Tap twice, or tap **Fit view** | Double-click, or click **Fit view** |
| Go back to the first view | Tap **Home view** | Click **Home view** |

### Answer a checklist {#operator-checklist}

A checklist covers the whole screen. Answer each line with **OK** or **Not OK**, or type the number or text that it asks for. Then type your name and tap **Finish**. What is still open is marked.

![A checklist in Operator with large buttons for OK and Not OK.](images/operator-checklist.png)

If something is not OK:

- Correct it, and tap **OK**.
- Or write what is wrong under **What is wrong?**. If the line does not stop the work, you can go on.
- If it stops the work, a lead can tap **Lead releases it** and type a name and a reason.
- If a gage is overdue, tap **Use another gage** and type the ID of the other one.

Type a number with a point or a comma for the decimals. A number such as `1,234` is refused, because it could mean two values.

**Start of a shift:** the list opens with the first instruction, and shows the note from the last shift. **End of a shift:** tap **End shift** and answer the list. Write a note for the next shift if something is left open.

### Report a problem {#report}

If something in the instruction is wrong or not clear, tell the author. It does not stop your work.

1. Tap **Report a problem** on the step. It is also there while a picture or video covers the screen.
2. Circle what you mean on the picture of the screen, or tap on it. **Take back** removes the last mark.
3. Tap what is the matter, such as **Out of sequence** or **Wrong tool**.
4. If you like, write what needs to be changed, and choose what it is about. A part that you circled is chosen by itself. Add your name if you want an answer.
5. Tap **Send**.

![The screen for a note to the author: a picture of the screen with a circle, and the kinds of problems.](images/operator-report.png)

Your note and the answer of the author are shown at the end of the instruction of that step. Without a network, the note waits on the device and is sent later.

### Change how the screen looks {#display}

Tap **Display** to choose the colors, the main color, the **Text size** and the font of this device. **As in the instruction** goes back to what the author chose. Every instruction on this device then looks like this.

![The panel Display with colors, text sizes and fonts.](images/operator-display.png)

## Follow an instruction in a browser {#browser}

Scan the code that the author shows, type the address, or open the file that you got. Nothing is installed.

![The browser page with a step: model at the left, and the text, tools and fasteners at the right.](images/browser.png)

1. If the page asks where you work, choose your place. To change it later, press the button with its name at the top.
2. Go through the steps with **Next** and **Previous**.
3. **Steps** shows the list. **Large text** and **Full screen** help on a TV or from a distance.

| To do this | Touch | Mouse | Keyboard |
| --- | --- | --- | --- |
| Next and previous step | Buttons, or swipe on the text | Buttons | Right and Left, or Page Down and Page Up |
| Scroll the text | Swipe up or down | Wheel | Down and Up |
| Turn the model | One finger | Left button | **R**, then the arrow keys. **Esc** ends it |
| Move the model | Two fingers | Right button | **Shift** and the arrow keys |
| Zoom | Pull two fingers apart | Wheel | **+** and **-** |
| Whole model | Tap twice | Double-click | **Home** |
| Play the step or the clip | **Play step** | **Play step** | **Space** |
| Full screen | **Full screen** | **Full screen** | **F** |

- Checks have to be ticked before the next step, as in Operator.
- Some checks ask for a measured value, a text, or **OK** or **Not OK**. The page shows the limits and judges the answer as Operator does. An answer that is not OK stops the work or needs a note, as the author chose. Only Operator lets a lead release it.
- The page does not keep these answers, and it does not know the gage list, so look at the calibration label of the gage.
- After the last step, press **Finish unit**. Its checks have to be done first. The page then forgets all ticks and answers, and the next unit begins with the first step. Arrow keys and swipes do not finish a unit.
- **Report a problem** is there when the author allows it while sharing. You see the notes that were sent from this browser, and their answers.
- Checklists for a unit or a shift, and all records, need Operator.
- If the device cannot show 3D, the page shows a picture of the model in each step.

**On an iPhone or iPad without a network,** the page does not work, because these devices only show a preview of files.

## Speak instead of typing {#voice}

Both programs take spoken commands in English. The words are recognized on the device itself, so it works without internet, and the sound is neither sent nor kept.

Click **Listen** or press **F8** in Author, or tap **Voice** in Operator. Say one command, then pause for a moment. The program shows what it heard. Say "What can I say" for a list.

**In both programs:**

| Say | What happens |
| --- | --- |
| "Next step", "go back", "first step", "last step", "go to step 5" | Goes to that step |
| "Play step", "stop" | Shows how the parts arrive, or ends what plays |
| "Whole model", "zoom in", "zoom out", "turn left", "turn right", "turn up", "turn down" | Changes the view |
| "Stop listening" | Turns the microphone off |

**Only in Operator:**

| Say | What happens |
| --- | --- |
| "Show instruction", "show tools", "show drawing", "close" | Opens or closes a panel |
| "Check done" | Ticks the next check, or answers the next question of a checklist with OK |

**Only in Author:**

| Say | What happens |
| --- | --- |
| "Add a step", "add a step called Mount the block" | Adds a step behind the current one |
| "Set the title to Fasten the block" | Changes the title |
| "Write Turn in both screws by hand" | Adds a sentence to the instruction |
| "Start dictation", "stop dictation" | Adds all that is said between them to the instruction |
| "Add tool torque wrench, 25 newton meters" | Adds a tool with its setting |
| "Add a warning: The edges are sharp" | Adds a line to the checks. Also with "caution", "note" and "check" |
| "Save" | Saves the project |

A command has to be all that you say between two pauses. So talking to a colleague does not turn the page. While a clip plays in Operator, only "stop" counts, because the microphone hears the clip too.

## Keyboard shortcuts {#shortcuts}

In Author:

| Keys | What they do |
| --- | --- |
| **F1** | Open this manual |
| **Ctrl+O** | Open a model or a project |
| **Ctrl+S** | Save |
| **Ctrl+Z** | [Undo](#undo) the last change |
| **Ctrl+Y** or **Ctrl+Shift+Z** | Redo it |
| **Ctrl+H** | Hide the selected parts, only in Author |
| **Ctrl+Shift+H** | Show all parts |
| **Ctrl+0** | Fit the view |
| **Ctrl+Shift+0** | Go back to the first view |
| **Ctrl+A** | Select the whole text of a field |
| **F2** | [Rename](#rename) the selected part |
| **F5** | Play the step |
| **F6** | [Preview](#preview) the step as the operator will see it |
| **F8** | Turn the voice on or off |

Those of the browser page are under [Follow an instruction in a browser](#browser).

## Solve common problems {#problems}

Look for what you see on the screen. If it is not here, search the manual in Author for a word of the message.

### Models and files {#problems-files}

| What you see | What to do |
| --- | --- |
| An Inventor assembly (`.iam`) does not open | Save it as STEP with AP214 in Inventor, and open that file |
| An Alibre assembly is missing parts | Put the files of all parts in the folder of the assembly, or save it as STEP in Alibre |
| Everything has the same color | Files from Alibre bring no colors yet. Save the model as STEP |
| The model is 25.4 times too small | The mesh file is in inches, but does not say so. Export it in millimeters, or as STEP |
| "This project needs a newer version of Spark Assembler" or a similar message | Install the newest version on every device |
| Author or the computer stopped before you saved | Start Author again. It [offers a copy](#recovery) of your work |
| "Changes are not protected against a crash" in the status bar | Save often, and point at the message to see the reason, such as a full disk |
| **Save** is gray | Nothing is open, or the file is read-only. Use **Save as...** |
| "The model file ... is not where it was" | The instruction still works. Choose the file with **File > Choose the model file...**, see [when the model changes](#model-file) |
| **Hide selected parts** is gray | Select a part first |

### Devices and the network {#problems-network}

| What you see | What to do |
| --- | --- |
| A phone or tablet cannot open the address | Check that it is in the same network, and that Windows lets Author through its firewall in private networks. Some guest networks keep devices apart |
| "This computer is not on a private network" | Connect the computer to the network of the shop. Sharing does not work in public networks |
| The page worked yesterday, but not today | The address is new each time you share. Scan the new code |
| A video does not play in the browser | Convert it to MP4 with H.264. It still plays in Operator |
| There is no **Shop folder** button in Operator | It is there when the instruction asks for the checklists of a shift. See [Checklists for each unit](#unit-checklists). The screen for reporting a problem has the button too |
| Notes from operators do not arrive | Choose the same shop folder in Author and on the device |

### AI program {#problems-ai}

| What you see | What to do |
| --- | --- |
| The AI program does not find Spark Assembler | Open Author, choose **AI > Connect an AI program...** and click **Turn on**. Then start the AI program again |
| It cannot get the model from Spark3D | Turn on **Manage > AI Assistant** there, and save the model. If several models are open, click the one that you mean |
| It cannot reach Alibre or Inventor | A CAD program that was started as administrator cannot be reached. Start it normally, or save the model as STEP |
| It says that a window is open in Author | Close that window, and ask again |

### Voice and camera {#problems-voice}

| What you see | What to do |
| --- | --- |
| Nothing is heard | On Windows, allow the microphone for desktop apps in the settings, under **Privacy & security**. On Linux Mint, choose it in the sound settings, under **Input** |
| A command is not understood | Say only the command, and pause before and after it. "What can I say" shows examples |
| No camera was found, or it cannot be used | Close other programs that use the camera, and allow it in the Windows settings. On Linux, it has to show up in other programs too |

If something else goes wrong, write it to the [list of issues](https://github.com/jraya113/Instructor/issues). Everyone can read that page, so leave out names and drawings of your company.

## Version and licenses {#about}

To see which version you have, choose **Help > About Spark Assembler Author...** in Author. In Operator, tap **About** on the first screen, or **Display** and then **About Spark Assembler** when an instruction is open.

The window also lists all open source software in Spark Assembler with its version, its license and what it is used for. **License texts** has the full texts.

## What Spark Assembler cannot do yet {#not-yet}

- Take a fixture away after a certain step
- Hide a part in several steps at once. Choose it in each of them
- Open Inventor assemblies and DWG drawings directly
- Say which steps a changed part is in, when it takes over a new version of the model
- Tell other tablets which steps are finished
- Fill in checklists in the browser, or print them in the PDF
- Convert videos, or make a video of the assembly
- Run as an app on Android, iPhone or iPad
- Work in other languages than English
