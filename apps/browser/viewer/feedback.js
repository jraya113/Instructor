// "Report a problem": the operator circles something on a picture of the screen, says what is the matter, and sends it to
// the author. Only there when the instruction is shared by an Author that takes notes, see docs/feedback.md.
import { pictureOfScreen } from "./screen_picture.js";

const kAddress = "notes"; // Beside the page
const kQuality = 0.85; // Of the JPEG file
const kPatience = 30000; // Milliseconds
// In shares of the width of the picture, as in apps/tablet/src/marked_picture.cpp
const kLine = 0.005;
const kRing = 0.03; // The radius of the ring around a tap
const kTap = 0.012; // A line that stays in here is a tap.
const kKinds = {
    // The names are those of feedback::Kind.
    order: "Out of sequence",
    tool: "Wrong tool",
    fastener: "Wrong fastener",
    part: "Wrong part",
    unclear: "Not clear",
    wrong: "Something else is wrong",
    idea: "Idea",
};

const get = (id) => document.getElementById(id);

async function authorTakesNotes() {
    if (!location.protocol.startsWith("http")) {
        return false; // The page was opened from a disk.
    }
    try {
        const answer = await fetch(kAddress);
        return answer.ok && (await answer.json()).takesNotes === true;
    } catch {
        return false; // Another server gives out the folder.
    }
}

/// The picture that the operator draws on. `onMark` gets the middle of each new mark, from 0 to 1.
class MarkedPicture {
    constructor(canvas, onMark, onChange) {
        this.canvas = canvas;
        this.onChange = onChange;
        this.current = null; // The mark that is being made
        canvas.addEventListener("pointerdown", (event) => {
            if (event.isPrimary && event.button === 0) {
                canvas.setPointerCapture(event.pointerId);
                this.current = [this.placeOf(event)];
                this.draw();
            }
        });
        canvas.addEventListener("pointermove", (event) => {
            if (this.current && event.isPrimary) {
                this.current.push(this.placeOf(event));
                this.draw();
            }
        });
        canvas.addEventListener("pointercancel", () => {
            this.current = null;
            this.draw();
        });
        canvas.addEventListener("pointerup", (event) => {
            if (this.current && event.isPrimary) {
                const middle = this.finish();
                onMark(middle);
            }
        });
    }

    show(picture) {
        this.picture = picture;
        this.canvas.width = picture.width;
        this.canvas.height = picture.height;
        this.marks = []; // Lines, in shares of the picture
        this.current = null;
        this.draw();
        this.onChange();
    }

    placeOf(event) {
        const box = this.canvas.getBoundingClientRect();
        const share = (value) => Math.min(1, Math.max(0, value));
        return [share((event.clientX - box.x) / box.width), share((event.clientY - box.y) / box.height)];
    }

    finish() {
        const [across, down] = [0, 1].map((k) => this.current.map((place) => place[k]));
        const [left, right, top, bottom] = [Math.min(...across), Math.max(...across), Math.min(...down), Math.max(...down)];
        const middle = [(left + right) / 2, (top + bottom) / 2];
        const isTap = right - left < kTap && ((bottom - top) * this.picture.height) / this.picture.width < kTap;
        this.marks.push(isTap ? [middle] : this.current);
        this.current = null;
        this.draw();
        this.onChange();
        return middle;
    }

    undo() {
        this.marks.pop();
        this.draw();
        this.onChange();
    }

    draw() {
        const { width, height } = this.picture;
        const pen = this.canvas.getContext("2d");
        pen.drawImage(this.picture, 0, 0);
        pen.lineCap = pen.lineJoin = "round";
        // Red with a white border can be seen on everything.
        for (const [color, thick] of [["#ffffff", 2], ["#e01b24", 1]]) {
            pen.strokeStyle = color;
            pen.lineWidth = Math.max(2, width * kLine) * thick;
            for (const mark of this.current ? [...this.marks, this.current] : this.marks) {
                pen.beginPath();
                if (mark.length === 1) {
                    pen.arc(mark[0][0] * width, mark[0][1] * height, width * kRing, 0, 2 * Math.PI);
                } else {
                    mark.forEach(([x, y]) => pen.lineTo(x * width, y * height));
                }
                pen.stroke();
            }
        }
    }

    /// As a JPEG file, or null when the browser cannot make one
    file() {
        return new Promise((resolve) => this.canvas.toBlob(resolve, "image/jpeg", kQuality));
    }
}

/// `viewer` says what the page shows:
/// - `step()`: the step, as in instruction.js, and `place()`: where the operator works, or null
/// - `newParts()`: the names of the parts that the step adds
/// - `modelView()`: the 3D view, or null
export class Feedback {
    constructor(viewer) {
        this.viewer = viewer;
        this.sent = new Map(); // What was sent since the page was loaded, by the ID of the step
        this.kind = "";
        this.about = new Set();
    }

    /// Shows the buttons when the author takes notes.
    async start() {
        if (!(await authorTakesNotes())) {
            return;
        }
        this.picture = new MarkedPicture(get("marks"), (middle) => this.nameThePart(middle), () => (get("undoMark").disabled = this.picture.marks.length === 0));
        for (const button of document.querySelectorAll(".report")) {
            button.hidden = false;
            button.addEventListener("click", () => this.open());
        }
        get("undoMark").addEventListener("click", () => this.picture.undo());
        get("cancelReport").addEventListener("click", () => get("report").close());
        get("sendReport").addEventListener("click", () => this.send());
        get("report").addEventListener("close", () => this.isHeld && this.viewer.modelView()?.play());
        get("kinds").replaceChildren(...Object.entries(kKinds).map(([kind, text]) => this.choice(text, () => this.kind === kind, () => (this.kind = kind))));
    }

    /// A button that stays pressed while it is chosen
    choice(text, isChosen, onClick) {
        const button = document.createElement("button");
        button.textContent = text;
        button.update = () => button.setAttribute("aria-pressed", isChosen());
        button.addEventListener("click", () => {
            onClick();
            this.update();
        });
        button.update();
        return button;
    }

    update() {
        document.querySelectorAll("#kinds button, #things button").forEach((button) => button.update());
    }

    open() {
        const step = this.viewer.step();
        this.isHeld = this.viewer.modelView()?.hold() ?? false; // The parts stay as they are on the picture.
        this.hasModel = !document.querySelector("dialog[open]");
        this.size = [innerWidth, innerHeight];
        this.picture.show(pictureOfScreen());
        this.kind = "";
        this.about.clear();
        get("things").replaceChildren();
        for (const tool of step.tools) {
            this.addThing([tool.name, tool.setting]);
        }
        for (const fastener of step.fasteners) {
            this.addThing([fastener.name, fastener.size]);
        }
        this.viewer.newParts().forEach((name) => this.addThing([name]));
        get("aboutWhat").hidden = get("things").childElementCount === 0;
        get("reportText").value = ""; // The name stays.
        get("reportForm").scrollTop = 0;
        this.say("");
        this.update();
        get("report").showModal();
    }

    addThing(texts) {
        const thing = texts.filter((text) => text).join(", ");
        const isThere = [...get("things").children].some((button) => button.textContent === thing);
        if (thing && !isThere) {
            const toggle = () => this.about.delete(thing) || this.about.add(thing);
            get("things").append(this.choice(thing, () => this.about.has(thing), toggle));
            get("aboutWhat").hidden = false;
        }
        return thing;
    }

    /// The note is also about the part of the model that the operator has circled.
    nameThePart([x, y]) {
        const [width, height] = this.size;
        if (!this.hasModel || width !== innerWidth || height !== innerHeight) {
            return; // The tablet was turned, so the model is not any more where the picture shows it.
        }
        const name = this.viewer.modelView()?.partAt(x * width, y * height);
        if (name) {
            this.about.add(this.addThing([name]));
            this.update();
        }
    }

    say(problem) {
        get("reportProblem").textContent = problem;
    }

    async send() {
        const text = get("reportText").value.trim();
        if (!this.kind) {
            this.say("Choose first what is the matter.");
            return;
        }
        if (!text && this.about.size === 0 && this.picture.marks.length === 0) {
            this.say("Mark what you mean on the picture, choose it from the list, or describe it.");
            return;
        }
        const step = this.viewer.step();
        const place = this.viewer.place();
        const note = {
            kind: this.kind, text, about: [...this.about], name: get("reportName").value.trim(),
            step: step.id, station: place?.station ?? "", place: place?.at ?? "",
        };
        get("sendReport").disabled = true; // Not twice
        this.say("Sending...");
        const problem = await this.deliver(note, await this.picture.file());
        get("sendReport").disabled = false;
        this.say(problem);
        if (problem) {
            return; // Everything is still there for another try.
        }
        this.sent.set(step.id, [...(this.sent.get(step.id) ?? []), [kKinds[note.kind], ...note.about, text].filter((each) => each).join("\n")]);
        get("report").close();
        if (this.viewer.step().id === step.id) {
            get("panel").querySelector(".sent")?.remove();
            get("panel").append(...this.sentElements(step));
            get("panel").querySelector(".sent").scrollIntoView({ block: "nearest" });
        }
    }

    /// Gives what went wrong, or nothing. The note is one line, and the picture follows it.
    async deliver(note, picture) {
        try {
            const answer = await fetch(kAddress, {
                method: "POST",
                headers: { "Content-Type": "application/octet-stream" },
                body: new Blob([JSON.stringify(note), "\n", picture ?? ""]),
                signal: AbortSignal.timeout(kPatience),
            });
            return answer.ok ? "" : (await answer.text()) || "The author's computer did not take the note.";
        } catch {
            return "The author's computer does not answer. Maybe the instruction is not shared any more. Try again, or tell the author.";
        }
    }

    /// What this device has sent about a step, for the end of its instruction
    sentElements(step) {
        const texts = this.sent.get(step.id) ?? [];
        if (texts.length === 0) {
            return [];
        }
        const box = document.createElement("div");
        box.className = "sent";
        box.setAttribute("role", "status");
        const title = document.createElement("h3");
        title.textContent = "Sent to the author";
        box.append(title);
        for (const text of texts) {
            const line = document.createElement("p");
            line.textContent = text;
            box.append(line);
        }
        return [box];
    }
}
