// Reports a problem from a shared instruction in Chrome or Edge, and looks at what arrives in the shop folder.
//   node tests/browser/feedback_check.mjs <instructor_share_notes> <project> <index.html of the published project> [picture folder]
// The instruction needs the steps of the sample, samples/shaft_support.winst.
import { spawn } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

/// Runs in the page. Gives what is wrong.
async function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const until = async (isSo, pause = 50) => {
        for (let i = 0; i < 10000 / Math.min(pause, 200) && !isSo(); ++i) {
            await new Promise((r) => setTimeout(r, pause));
        }
        return isSo();
    };
    const press = (id, text) => [...get(id).children].find((each) => each.textContent.startsWith(text)).click();
    const marks = get("marks");
    marks.setPointerCapture = () => {}; // Only for real pointers
    /// Draws a line through these places, from 0 to 1.
    const draw = (...places) => {
        const box = marks.getBoundingClientRect();
        const send = (type, [x, y]) => marks.dispatchEvent(new PointerEvent(type, { clientX: box.x + x * box.width, clientY: box.y + y * box.height, isPrimary: true, pointerType: "touch", bubbles: true }));
        send("pointerdown", places[0]);
        places.forEach((each) => send("pointermove", each));
        send("pointerup", places.at(-1));
    };

    const button = document.querySelector("header .report");
    expect(await until(() => !button.hidden), "The button is there");
    expect(await until(() => document.body.dataset.shows === "3d"), "The model is shown in 3D");
    document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());
    get("next").click();
    await new Promise((r) => setTimeout(r, 1700)); // The parts have arrived.
    button.click();
    expect(get("report").open && marks.width > 500, "A picture of the screen is shown");
    const pixel = (x, y) => [...marks.getContext("2d").getImageData(x * marks.width, y * marks.height, 1, 1).data].join();
    const view = get("canvas").getBoundingClientRect();
    const middle = [(view.x + view.width / 2) / innerWidth, (view.y + view.height / 2) / innerHeight];
    expect(pixel(...middle) !== pixel((view.x + 20) / innerWidth, (view.bottom - 20) / innerHeight), "The model is on the picture");

    get("sendReport").click();
    expect(get("reportProblem").textContent.includes("what is the matter"), "A kind is needed");
    press("kinds", "Wrong tool");
    get("sendReport").click();
    expect(get("reportProblem").textContent.includes("Mark what you mean"), "A mark, a thing or a text is needed");
    draw(middle);
    const named = [...document.querySelectorAll('#things [aria-pressed="true"]')].map((each) => each.textContent);
    expect(named.length === 1 && instructionModel.parts.some((each) => each.name === named[0]), "The part under the mark is chosen: " + named);
    expect(!get("undoMark").disabled, "The mark can be taken back");
    get("undoMark").click();
    expect(get("undoMark").disabled, "It is gone");
    const [x, y] = middle;
    draw([x - 0.1, y - 0.1], [x + 0.1, y - 0.1], [x + 0.1, y + 0.1], [x - 0.1, y + 0.1], [x - 0.1, y - 0.1]);
    expect(pixel(x, y - 0.1).startsWith("224,27,36"), "The mark is red: " + pixel(x, y - 0.1));
    get("reportText").value = 'Use the "long" key <b>\nplease';
    get("reportName").value = "Sam";

    const real = window.fetch;
    window.fetch = () => Promise.reject(new TypeError("No network"));
    get("sendReport").click();
    expect(await until(() => get("reportProblem").textContent.includes("does not answer")), "The page says when it cannot send");
    expect(get("report").open && get("reportText").value !== "", "Nothing is lost then");
    window.fetch = real;
    get("sendReport").click();
    expect(await until(() => !get("report").open), "The note is sent: " + get("reportProblem").textContent);
    expect(document.querySelector(".sent")?.textContent.includes('Use the "long" key <b>'), "The step shows what was sent");

    const hears = () => document.dispatchEvent(new Event("visibilitychange")) && document.querySelector(".sent").textContent.includes("It is the long one now");
    expect(await until(() => hears(), 500), "The answer of the author arrives");
    expect(document.querySelector(".sent h3").textContent === "Changed by the author", "The step says what the author did");
    expect(!document.querySelector(".sent").textContent.includes("Alex"), "Names stay in the shop");

    get("previous").click();
    expect(!document.querySelector(".sent"), "Other steps do not");
    document.dispatchEvent(new KeyboardEvent("keydown", { key: "ArrowRight" }));
    expect(document.querySelector(".sent"), "It is still there after going back");
    button.click();
    expect(get("reportText").value === "" && get("reportName").value === "Sam" && get("undoMark").disabled, "The next note is empty, but knows the name");
    document.dispatchEvent(new KeyboardEvent("keydown", { key: "ArrowRight" }));
    expect(get("number").textContent === "Step 2 of 4", "Keys do not change the step behind it");
    return { wrong, named };
}

const [program, project, page, pictures] = process.argv.slice(2);
const shop = mkdtempSync(join(tmpdir(), "feedback-check-"));
const server = spawn(program, [project, dirname(resolve(page)), shop]);
let wrong = [];
/// The author answers as soon as there is a note.
const answering = setInterval(() => {
    const folder = join(shop, "feedback", "notes");
    const note = existsSync(folder) && readdirSync(folder).find((each) => each.endsWith(".json"));
    if (note) {
        clearInterval(answering);
        const answer = { format: "Instructor answer", version: 1, id: "a1", note: note.replace(".json", ""), state: "done", text: "It is the long one now", name: "Alex", written: new Date().toISOString().slice(0, 19) + "+00:00" };
        mkdirSync(join(shop, "feedback", "answers"));
        writeFileSync(join(shop, "feedback", "answers", "a1.json"), JSON.stringify(answer));
    }
}, 50);
try {
    const address = await new Promise((resolve, reject) => {
        server.stdout.once("data", (data) => resolve(String(data).trim()));
        server.stderr.once("data", (data) => reject(new Error(String(data))));
        server.once("error", reject);
    });
    const used = await evaluateIn(address, `(${useIt})()`, ["--window-size=1280,800"]);
    wrong = used.wrong;
    const notes = readdirSync(join(shop, "feedback", "notes"));
    if (notes.length !== 1) {
        wrong.push(`One note should have arrived, not ${notes.length}`);
    } else {
        const note = JSON.parse(readFileSync(join(shop, "feedback", "notes", notes[0]), "utf8"));
        const isRight = note.kind === "tool" && note.name === "Sam" && note.text === 'Use the "long" key <b>\nplease' && note.stepNumber === 2 && note.picture;
        if (!isRight || String(note.about) !== String(used.named)) {
            wrong.push("The note is not as written: " + JSON.stringify(note));
        }
        const picture = join(shop, "feedback", "pictures", note.id + ".jpg");
        if (readFileSync(picture).length < 10000) {
            wrong.push("The picture is empty");
        }
        if (pictures) {
            copyFileSync(picture, join(pictures, "browser_note.jpg"));
        }
    }
} finally {
    clearInterval(answering);
    const ended = new Promise((resolve) => server.once("exit", resolve));
    server.stdin.end();
    await ended;
    rmSync(shop, { recursive: true, force: true });
}
wrong.forEach((each) => console.log("WRONG: " + each));
console.log(wrong.length === 0 ? "All good" : "");
process.exitCode = wrong.length === 0 ? 0 : 1;
