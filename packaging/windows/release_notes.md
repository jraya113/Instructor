**For Windows and for Linux Mint,** 64-bit, with an Intel or AMD processor.

| Your computer | Download |
| --- | --- |
| Windows 10 (version 1809 or later) or Windows 11 | `SparkAssembler-2027.1.1-windows-x64-setup.exe`, the installer |
| The same, without installing | `SparkAssembler-2027.1.1-windows-x64.zip` |
| Linux Mint 21.3, 22 or 27 | `SparkAssembler-2027.1.1-linux-mint-x64.deb` |

There is no version for Fedora yet. The tests ran on Windows 11, and on the base systems of Linux Mint 21.3, 22.3 and 27 with a virtual screen.

This is an early test version of both apps. You can skip the earlier versions.

**On Windows**

1. Download the Windows installer `SparkAssembler-2027.1.1-windows-x64-setup.exe` below and start it. It needs no administrator rights.
2. Windows may show "Windows protected your PC", because the programs are not signed yet. Choose **More info**, then **Run anyway**.
3. Open the Start menu and type `Spark Assembler`. **Spark Assembler Author** writes instructions, **Spark Assembler Operator** follows them, and **Spark Assembler sample** opens a sample.

A double-click on a `.winst` file opens it in Author. To remove the programs, open **Installed apps** in the Windows settings. Your own files and settings stay.

**If Instructor is installed,** the setup replaces it and suggests the same folder, so Spark Assembler may be in a folder that is still called `Instructor`. That does no harm. You can choose another folder during the setup.

**Without installing:** download the ZIP file for Windows, `SparkAssembler-2027.1.1-windows-x64.zip`, instead, right-click it and choose **Extract All**. Start `SparkAssemblerAuthor.exe` or `SparkAssemblerOperator.exe` in the new folder. Both downloads have the same programs.

**On Linux Mint**

1. Download `SparkAssembler-2027.1.1-linux-mint-x64.deb` below, double-click it and choose **Install Package**. Or run `sudo apt install ./SparkAssembler-2027.1.1-linux-mint-x64.deb` in the folder of the file. It asks for the password of an administrator.
2. Open the menu and type `Spark Assembler`. Both programs and the sample are there.

To remove it, right-click a program in the menu and choose **Uninstall**. Your own files and settings stay. Videos that you record with the camera in Author are WebM files there, not MP4. Taking the open model from Alibre or Inventor only works on Windows.

**New since Trial 11: the program is called Spark Assembler.** Until Trial 11 it was called Instructor.

**New version numbers:** they have the year, the month and the build in that month. So 2027.1.1 is the first build of January 2027. It comes after Trial 11.

- Your instructions, settings, records and the AI connection stay. The installer replaces an installed Instructor.
- If you had pinned a program to the taskbar, pin it again. Windows may ask once more whether it may use the network.
- Spark Vault finds the program after an installation with the installer. It does not look for the programs from the ZIP file under their new name yet.

**New since Trial 10**

- **After a crash or a power cut,** Author offers a copy of the work that you had not saved. The copy is at most a few seconds old, or up to two minutes with a very large instruction. Your own file stays as it is until you save.
- **Measured values in the browser:** the page asks for the value, shows its limits and judges it as Operator does. Before, one tap passed such a check, without showing the limits. The page does not keep the answers, so use Operator when they have to be recorded.
- **Finish unit** in the browser takes back all ticks and answers, and the next unit begins with the first step.

Publish your instructions again to have both in their browser pages.

**New since Trial 8**

- **Undo and Redo:** Author takes back every change of the instruction, up to 200 of them, also after saving. Use Ctrl+Z and Ctrl+Y, the bar or the menu **Edit**.
- **Hide parts in one step,** or let operators look through them, such as a housing with the work inside.
- **Phases:** group the steps of a long instruction under names such as "Build the frame".
- **Title:** give the instruction a title of its own. Operator, browsers and the PDF show it.
- **Names of parts:** you can rename every part.
- **PDF:** choose A4 or Letter, and the view. New parts are blue and listed, and checks show their limits.
- **Clear models:** parts are shaded with dark edges, and round and bending parts have an outline too, in Author, Operator, browsers and the PDF. Publish an instruction again to have the edges in its browser page.
- **Newer models:** in STEP, 3MF and other mesh files, a part that got another name keeps its steps while its shape and place are the same. Mirrored parts and copies of a pattern get better names in a coming version of Spark3D, and most of them keep their steps too.
- **Home view** in both programs goes back to the first view.

**Corrected since Trial 8.** An operator test on a real screen found these faults:

- A Spark3D file with several models opened only the first one. Author now asks which one you mean. Operator and AI programs open the assembly first, and name the others.
- Mirrored parts and copies of a pattern had names such as "Mirror1". They now have the name of their part.
- When the 3D view was turned by accident, the pictures in the PDF and for browsers showed it that way.
- Pale parts were hard to see, and parts of one color ran together.
- Warnings and cautions looked like any other text. They have a color, a border and a heading now.
- A drawing in Operator took the instruction away.
- After **Finish unit**, Operator did not say whether a record was saved, and where.
- A triple click selected only one line of the instruction of a step.
- The user manual opened at its end instead of its beginning.
- On a dark Windows, the chosen step could hardly be seen while you worked in another list.

**New since Trial 7**

- **Preview:** press F6 in Author, or click **Preview**. Operator opens in a window of its own at the current step, with changes that you have not saved. Nothing is recorded there. After a change, press F6 again.
- **Link to the assembly:** an instruction knows the model file that it was made from. When you open the instruction and the assembly has changed, Author names the parts that are new, gone, moved or have another shape, and offers to take over the new model. Your steps stay. You can also compare with **File > Compare with the model file**. For an instruction from an earlier trial, choose the file once with **File > Choose the model file**. Spark Vault does not show the link yet.

**New since Trial 6**

- **User manual:** built into both programs, with pictures. Press F1 in Author, or tap **Help** in Operator.
- **Assembly fixtures:** mark parts and assemblies that only hold or guide the product. They stay in one piece, are there in every step, and no step adds them. Select them in Author and choose **View > Assembly fixture**.

**New since Trial 5**

- **AI writes the first draft:** an AI program such as Claude takes the model that is open in Spark3D, looks at its parts, and writes the first steps in Author. You check and correct them. To connect it, choose **AI > Connect an AI program** in Author, **Turn on**, and once **Add to the Claude desktop app**. In Spark3D, save the model and turn on **Manage > AI Assistant**. Then ask Claude: "Get the model from Spark3D into Spark Assembler and write the first steps." The AI program sends names of parts and pictures of the model to its maker.
- **AI with other CAD programs:** taking the open model from **Alibre Design** and **Autodesk Inventor** is built in, but nobody has tried it yet. If it does not work, save the model as STEP and tell the AI program where the file is. That also works for all other CAD programs.
- **Spark3D:** Spark Assembler reads the files that Spark3D saves since v0.8.0-review.14, with parts in several versions, shapes that an assembly makes itself, unfolded sheet metal, and texts of drawings.
- **About:** the version, all open source software and its licenses, in the menu **Help** of Author and on the start screen of Operator.
- **Icons** for both programs, the installer and `.winst` files.

**Corrected since Trial 5**

- Bolts and other parts that a pattern repeats in a Spark3D assembly were missing in files that Spark3D saved before v0.8.0-review.14. They are shown now, except when the pattern leaves some copies out. Copies in newer files were named after the pattern. Now they have the name of the part, so they count as bolts.

**New since Trial 3**

- **Cables and hoses** that the model leaves out: draw them in Author on the page **Cables**.
- **Plugs and grommets** get narrow while they pass their hole. **Rings** and other soft parts can stretch.
- **Connectors** move with the end of their cable.
- **Colors, fonts and text sizes** for each instruction, and for the apps themselves.
- **Report a problem:** operators circle on the screen what is wrong and send a note to the author. The answer shows at the step. This needs a shop folder that Author and Operator both reach. Browsers can send notes too, when the author allows it while sharing.
- **Pictures and videos** for a step straight from a camera, or from a phone on the same network, on the tab **Media** in Author.

**Corrected since Trial 3**

- A part that a Spark3D assembly places in another version, such as 80 mm instead of 50 mm, was shown in the wrong version. Files that Spark3D saves since v0.8.0-review.14 have the right shape. In older files the part is left out, and Author, Operator, the browser page and the PDF say so. Open older projects from such assemblies again from the Spark3D file.
- Parts that cannot be shown are now named to operators too, such as parts of an Alibre assembly whose files are missing, or parts without a shape in a STEP file.
- Videos did not play in Operator. The screen stayed black.
- Drawings in Operator always opened on page 1, also when the author had chosen another page.
- Dragging a point of a cable also turned the 3D view.
- The note for the next shift was hidden above its list.
- The first page of a PDF showed a pale shape of a bending part.
- Flat faces of STL, 3MF and other mesh models looked round.
- Empty check boxes in Author looked ticked when Windows is dark.

**New since Trial 2**

- **Tools:** a library of 577 tools in metric and inch sizes, with normal, deep and impact sockets up to 2 inch. Keys, bits, wrenches and sockets show on the screw in the 3D view.
- **Movement:** parts arrive from a side where nothing is in the way, or from the side that you choose.
- **Steps:** Operator lists all steps with the current one highlighted. In Author, you drag them into another order.
- **Dividing the work** between workstations and people.
- **Checklists** for units and shifts, measurements with limits, gages with calibration dates, and records in a folder of your shop. All of them are optional.
- **Parts that bend:** cables, hoses, sheets and seals change their shape during a step.
- **Voice:** commands and dictation, without the internet.
- **Drawings and PDF:** drawings beside the 3D model, and export of the instruction to PDF.
- **Browser:** the 3D model turns, and **File > Publish for browsers > Share on the network** gives phones, tablets and TVs an address and a QR code.

**Keep a copy of your files.** Version 2027.1.1 opens files from all earlier versions. Trial 8 and older cannot open files with phases, with parts that a step hides or makes see-through, or with a model that is not the main one of its Spark3D file. In other files they lose the names that you gave to parts when a newer model is taken over later. Trial 7 and older also lose the link to the assembly when they save. Trial 6 and older cannot open files with fixtures. Trial 3 cannot open files that use drawn cables, plugs, connectors or stretched parts, or that have parts left out, and if it saves a file, its colors and fonts are lost. Trial 2 also cannot open files that use stations, checklists or bending parts.

**Not in this version:** Inventor assemblies (save them as STEP first), tablets that tell each other which steps are finished, checklists in the browser and in the PDF, an app for Android.

**Not checked yet**

- The AI connection fetched an open assembly from Spark3D v0.8.0-review.14, showed pictures of it and wrote steps. That was with the Linux version of both programs. On Windows it opened an assembly file from Spark3D, showed pictures of it and wrote steps. Taking the open model from a running Spark3D was only tested with a stand-in there. Nobody has tried it with Claude itself yet. The connections to Alibre and Inventor were not tested at all.
- These were looked at in Trial 10 on a real screen of a Windows 11 PC, by the AI that writes this program: the main windows of Author and Operator, edges, undo, phases, hidden and see-through parts, the preview, the choice of a model, the message after **Finish unit**, the user manual, the lists of software and the installer. No person has worked with this version yet.
- Nobody has looked at these on a real screen yet: renaming a part, the finished PDF, the browser page with edges, its measured values, the question about work that was not saved, the messages about a changed assembly, and the assembly fixtures.
- Since then, Author's window and the rules for moving through the steps in Operator and in browsers were reorganized inside. They should look and work as before. Automatic tests passed, but nobody has looked at them on a real screen yet.
- The link to the assembly was tried with copies of a real Spark3D assembly that a script changed, not yet with Spark Vault or with changes made in Spark3D itself.
- Nobody has built a real product with these instructions yet.
- Replacing an installed Instructor with this setup has not been tried on Windows. The automatic test there installs and updates a copy under another name.
- Linux Mint: nobody has tried the package on a real computer yet, with its desktop, graphics card, microphone or camera.
- Alibre, Inventor and FBX files: only public samples were tried.
- Voice commands: nobody has tried them with a real microphone yet.
- Pictures and videos from a camera or a phone: only tested with made-up pictures, not with a real camera or phone.

The licenses of all libraries are in the folder `licenses`.

SHA-256 of the installer: `HASH`

SHA-256 of the ZIP file: `HASH`

SHA-256 of the package for Linux Mint: `HASH`
