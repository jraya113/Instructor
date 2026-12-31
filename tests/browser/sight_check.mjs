// A step can hide parts, or let the operator look through them. Uses a copy of the published sample.
//   node tests/browser/sight_check.mjs <folder of the sample>
import { cp, mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

/// Runs in the page. Gives what is wrong.
async function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const wait = (time) => new Promise((r) => setTimeout(r, time));
    for (let i = 0; i < 100 && document.body.dataset.shows !== "3d"; ++i) {
        await wait(100);
    }
    expect(document.body.dataset.shows === "3d", "The model is shown in 3D");
    /// The last step from the same side each time, when its parts have arrived
    const pictureOfStep = async (i) => {
        get("steps").children[i].click();
        await wait(1700);
        get("canvas").focus();
        return new Promise((r) => {
            document.body.dispatchEvent(new KeyboardEvent("keydown", { key: "Home", bubbles: true }));
            requestAnimationFrame(() => {
                const { width, height } = get("canvas");
                const copy = new OffscreenCanvas(width, height).getContext("2d");
                copy.fillStyle = "white"; // The canvas has no background of its own.
                copy.fillRect(0, 0, width, height);
                copy.drawImage(get("canvas"), 0, 0);
                r(copy.getImageData(0, 0, width, height).data);
            });
        });
    };
    const difference = (a, b) => a.reduce((sum, each, i) => sum + Math.abs(each - b[i]), 0);
    const hidden = await pictureOfStep(1);
    expect(document.querySelector("#panel .hiddenParts")?.textContent === "In place, but not shown in this step: Base", "The page names the hidden part");
    const seeThrough = await pictureOfStep(2);
    expect(!document.querySelector("#panel .hiddenParts"), "Only one step hides it");
    const normal = await pictureOfStep(3);
    const whole = difference(hidden, normal);
    const little = difference(hidden, seeThrough);
    expect(whole > 0, "A hidden part is not drawn");
    // The first step has drawn the part as a solid one, and that must not stay.
    expect(little > 0 && little < whole / 2, `Only a little is left of a see-through part: ${little} of ${whole}`);
    return wrong;
}

const folder = await mkdtemp(join(tmpdir(), "instructor-sight-"));
try {
    await cp(process.argv[2], folder, { recursive: true });
    const change = async (name, variable, by) => {
        const text = await readFile(join(folder, name), "utf8");
        const start = "var " + variable + " = ";
        const value = JSON.parse(text.slice(text.indexOf(start) + start.length, text.lastIndexOf(";")));
        by(value);
        await writeFile(join(folder, name), start + JSON.stringify(value) + ";\n");
    };
    // All steps have all parts from the start and no checks, so that only the first part makes a difference.
    await change("instruction.js", "instruction", ({ steps }) => {
        steps.forEach((step) => (step.notes = []));
        steps[1].hiddenText = "In place, but not shown in this step: Base";
    });
    await change("model.js", "instructionModel", (model) => {
        model.version = 3;
        model.parts.forEach((part) => (part.from = 0));
        model.arrivals = model.arrivals.map(() => []);
        model.hidden = [[], [0], [], []];
        model.seeThrough = [[], [], [0], []];
    });
    const wrong = await evaluateIn(pathToFileURL(join(folder, "index.html")).href, `(${useIt})()`);
    wrong.forEach((each) => console.log("WRONG: " + each));
    console.log(wrong.length === 0 ? "All good" : "");
    process.exitCode = wrong.length === 0 ? 0 : 1;
} finally {
    await rm(folder, { recursive: true, force: true });
}
