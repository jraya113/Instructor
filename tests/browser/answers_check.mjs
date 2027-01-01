// A check of a step can ask for a value. Uses a copy of the published sample.
//   node tests/browser/answers_check.mjs <folder of the sample>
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
    const isAt = (step) => get("number").textContent.startsWith(`Step ${step} of`);
    const boxes = () => [...document.querySelectorAll(".question")];
    const type = (field, text) => {
        field.value = text;
        field.dispatchEvent(new InputEvent("input", { bubbles: true }));
    };
    const button = (box, name) => [...box.querySelectorAll("button")].find((each) => each.textContent === name);
    const next = () => get("next").click();

    const [length, label] = boxes();
    const value = length.querySelector(".value");
    expect(length.textContent.includes("19.8 to 20.2 mm") && length.textContent.includes("Measure with CAL-14"), "The limits and the gage are shown");
    expect(document.querySelector(".noRecord") !== null, "The page says that it keeps no record");
    length.click();
    next();
    expect(isAt(1), "A tap is no answer");
    expect(document.querySelector(".reminder")?.textContent === "Answer the checks before you go on.", "The page says why");
    expect(document.activeElement === value && length.classList.contains("missing"), "The first open question is chosen");

    type(value, "21");
    expect(length.dataset.verdict === "bad" && length.textContent.includes("Outside the limits"), "A value outside of the limits is not OK");
    value.dispatchEvent(new KeyboardEvent("keydown", { key: "ArrowRight", bubbles: true }));
    button(label, "OK").click();
    next();
    expect(isAt(1), "It stops the work");
    type(value, "20,1");
    expect(length.dataset.verdict === "good" && !length.classList.contains("missing"), "A value inside of the limits is OK");
    expect(!document.querySelector(".reminder"), "The reminder goes away");

    button(label, "Not OK").click();
    const note = label.querySelector(".wrong");
    expect(!note.hidden, "A check that does not stop the work asks what is wrong");
    next();
    expect(isAt(1) && document.activeElement === note, "It needs a note");
    type(note, "Torn");
    next();
    expect(isAt(2), "Then the work goes on");
    get("previous").click();
    expect(boxes()[0].querySelector(".value").value === "20,1" && boxes()[1].querySelector(".wrong").value === "Torn", "The answers are still there");
    expect(button(boxes()[1], "Not OK").getAttribute("aria-pressed") === "true", "So is the button");

    [2, 3, 4].forEach((step) => {
        document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());
        next();
        expect(isAt(step), `The work goes on to step ${step}`);
    });
    next();
    expect(isAt(4) && document.querySelector(".reminder") !== null, "An open check in the last step holds the unit back");
    document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());
    get("next").dispatchEvent(new MouseEvent("click", { bubbles: true, detail: 2 }));
    expect(isAt(4), "A double-click does not finish the unit");
    next();
    expect(isAt(1) && document.querySelector(".finished") !== null, "The next unit begins with the first step");
    expect(boxes()[0].querySelector(".value").value === "" && boxes().every((each) => each.dataset.open === "true"), "The answers are gone");
    expect(get("steps").querySelector(".done") === null, "No step is done yet");
    return wrong;
}

const folder = await mkdtemp(join(tmpdir(), "instructor-answers-"));
try {
    await cp(process.argv[2], folder, { recursive: true });
    const file = join(folder, "instruction.js");
    const start = "var instruction = ";
    const text = await readFile(file, "utf8");
    const instruction = JSON.parse(text.slice(text.indexOf(start) + start.length, text.lastIndexOf(";")));
    instruction.steps[0].notes = [
        { kind: "check", text: "Length of the base", question: { id: "", kind: "measure", min: 19.8, max: 20.2, unit: "mm", gage: "CAL-14", stop: true } },
        { kind: "check", text: "The label is whole", question: { id: "", kind: "ok", stop: false } },
    ];
    await writeFile(file, start + JSON.stringify(instruction) + ";\n");
    const wrong = await evaluateIn(pathToFileURL(join(folder, "index.html")).href, `(${useIt})()`);
    wrong.forEach((each) => console.log("WRONG: " + each));
    console.log(wrong.length === 0 ? "All good" : "");
    process.exitCode = wrong.length === 0 ? 0 : 1;
} finally {
    await rm(folder, { recursive: true, force: true });
}
