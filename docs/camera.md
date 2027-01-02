# Pictures and videos taken in Author

The author can take pictures and videos for a step without copying files. Both ways are in the pictures of a step in Author. Operators cannot take pictures, because the owner wants it so.

| Button | What it uses |
| --- | --- |
| **Camera...** | A camera of this computer or tablet, on Windows and Linux |
| **From phone...** | The camera of an Android phone or an iPhone. Nothing is installed on it |

## Camera

`CameraDialog` in `apps/desktop` shows what the camera sees. It begins with the camera at the back of a tablet. It stays open, so several pictures and videos can be taken for the same step.

- Pictures become JPEG files. They have the size of the camera's video, up to 1920 x 1080.
- On Windows, videos are MP4 with H.264 and AAC, which browsers play nearly everywhere. On Linux they are WebM with VP8 and Opus, because we ship no encoder for H.264 (see `THIRD_PARTY.md`). Current browsers play them, iPhones and iPads since iOS 17.4. One can take up to 10 minutes. Closing the window finishes it first.
- The camera is on only while the window is open, and the microphone only while a video with sound is recorded.

## Phone

1. Author shows a QR code, and the phone opens it in its browser. Both have to be on the same private network.
2. The page offers **Take a picture**, **Take a video** and **Choose from this phone**. The author can also choose the step there, and so walk along the line and fill several steps.
3. Each file arrives in its step at once.

| Part | What it does |
| --- | --- |
| `PhoneInbox` in `src/share` | The server. No Qt |
| `apps/browser/phone/phone.html` | The page, one file without other scripts. It is built into Author |
| `PhoneDialog` in `apps/desktop` | The window with the code. It puts the files into the project |

**What keeps it safe:** It uses the same rules as sharing an instruction (see [Browser viewer](browser_viewer.md)): only private addresses, and an access code that is new each time. It listens only while the window is open. The phone can only add pictures and videos of known kinds, up to 500 MB each. It gets the title and the names of the steps, but nothing else of the instruction. As there, plain `http` does not hide this from someone who records the traffic of the network.

**Why the page uses file inputs:** Browsers let a page show the camera itself only with `https`. A file input with `capture` opens the camera app of the phone instead, and needs no certificate.

**Pictures** are made smaller on the phone, to 2560 pixels at most, and written again as JPEG. That also turns them the right way up and leaves out the place where they were taken. The input asks for JPEG only, because iPhones otherwise may send HEIC, which Author does not read.

**Videos** are sent as they are:

| Kind | Author and Operator | Browsers |
| --- | --- | --- |
| MP4 with H.264 | Yes | Nearly all |
| MOV, as iPhones make it | Yes | Not all |
| H.265 (HEVC), from newer phones | Yes | Not all |

Author says when an H.265 video arrives, and publishing names all clips that few browsers play. On an iPhone, Settings, Camera, Formats, Most Compatible makes H.264 videos. Converting videos in Author comes with Phase 4.

## Tests

- `phone_inbox_tests.cpp`: the server, with wrong codes, steps and files.
- `phone_check.mjs`: the page in Chrome or Edge.
- `camera_dialog_tests.cpp`: both windows. They use drawn frames and this computer's own address, and turn on no camera and no microphone.
- A person has to try a real camera, an iPhone and an Android phone.
