# Preview in Author

The author sees the instruction as operators will, with changes that are not saved. **Preview** is in the bar and in the menu **View** of Author, with the key F6.

## How it works

Author starts the real Operator, so the preview can never look different from what the shop gets. There is no second set of screens.

1. `desktop::Preview` saves the project as it is now into a temporary folder. The file and the state "not saved" of the author stay as they are.
2. It starts `SparkAssemblerOperator --preview=<folder>` from the folder of Author, and listens on a local socket with the name of that folder. Only the same user can reach it.
3. `tablet::PreviewLink` connects, and gets one line of JSON for each request: the file in the folder, the step, and the name of the instruction, because the temporary file has none.
4. When the author asks again, Author writes a new file and sends the next line. The window that is open shows it. If several requests come while a file is being read, only the newest counts.
5. The socket closes with Author, and then the preview closes too. Author removes the folder.

`shared/preview_mode.hpp` has what both sides agree on.

## What is different from real work

| What | In the preview |
| --- | --- |
| Shop folder | There is none, whatever was chosen on this computer, and none can be chosen. `shared::ShopFolder` sees to that |
| Records of checklists | Go to the temporary folder. `shared::DeviceFolder` gives it |
| Checklists for shifts | Not shown, because they belong to the shop |
| Checklists for each unit | Shown. All can be left without answers. Those before the work only come at the first step |
| Steps before the one shown | Count as done, so no step waits for another one |
| Stations | It begins with all steps. The button with the place lets the author choose one |
| **Report a problem** | Not there |
| **Display** | Begins with the look of the instruction each time. The settings are not those of the real Operator on this computer |

Whoever adds something to Operator that writes outside of `shared::DeviceFolder`, or that others can see, has to leave it out when `shared::IsPreview()` is true.

## Not built

- A preview of the page for browsers. `Publish for browsers` shows that.
- The preview does not follow each change by itself, because saving a large model takes time.
