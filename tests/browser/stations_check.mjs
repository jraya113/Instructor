// Divides the work of a published sample between two stations, and uses it like the operators there. The author has also
// chosen a look, and has grouped the last three steps into a phase.
//   node tests/browser/stations_check.mjs <index.html in a published folder>
import { appendFileSync, cpSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

const kDivided = `
instruction.stations = [{ id: "a", name: "Station 1", places: [{ id: "l", name: "Left" }, { id: "r", name: "Right" }] }, { id: "b", name: "Station 2", places: [] }, { id: "c", name: "Station 3", places: [] }];
Object.assign(instruction.steps[0], { station: "a" });
Object.assign(instruction.steps[1], { station: "a", place: "l" });
Object.assign(instruction.steps[2], { station: "a", place: "r", after: [instruction.steps[1].id, "gone"] });
Object.assign(instruction.steps[3], { station: "b" });
instruction.phases = [{ id: "f", name: "Finish" }];
instruction.steps.slice(1).forEach((each) => (each.phase = "f"));
instruction.look = { font: "Some \\"font\\"", textPercent: 150, colors: { page: "#102030", accent: "#ffd400", "accent-ink": "#000000" } };
`;

/// Runs in the page. Gives what is wrong.
function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const number = () => get("number").textContent;
    const choose = (name) => [...get("placeButtons").children].find((each) => each.textContent === name).click();
    const tick = () => document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());
    const buttons = () => [...get("steps").querySelectorAll("button")];
    const rows = () => [...get("steps").children].map((each) => (each.localName === "h3" ? each.textContent : "step")).join();
    const titles = () => buttons().map((each) => each.textContent.replace(/^\S+\s+/, ""));

    const style = (element) => getComputedStyle(element);
    expect(style(document.body).backgroundColor === "rgb(16, 32, 48)", "The page has the color that the author chose");
    expect(style(get("next")).backgroundColor === "rgb(255, 212, 0)" && style(get("next")).color === "rgb(0, 0, 0)", "So have the buttons");
    expect(style(get("panel")).backgroundColor === "rgb(255, 255, 255)", "Other colors stay as usual");
    expect(style(document.body).fontSize === "27px", "The text is larger");
    expect(style(document.body).fontFamily.includes("Some") && style(document.body).fontFamily.endsWith("sans-serif"), "The font is the chosen one, or a usual one");
    expect(get("places").open, "The page asks for the place");
    expect(get("placeButtons").children.length === 6, "Two places, three stations and all steps");
    choose("Station 1, Right");
    expect(!get("places").open && get("place").textContent === "Station 1, Right", "The place is shown");
    expect(number() === "Step 1 of 2", "Only the steps for this place count");
    expect(titles().join() === [instruction.steps[0].title, instruction.steps[2].title].join(), "Only these steps are in the list");
    expect(rows() === "step,Finish,step", "The name of the phase is above its first step at this place");

    if (document.querySelector('[aria-checked="false"]')) {
        buttons()[1].click();
        expect(number() === "Step 1 of 2" && document.querySelector(".reminder") !== null, "Open checks hold the operator back in the list too");
        tick();
    }
    buttons()[1].click();
    expect(number() === "Finish \u00b7 Step 2 of 2" && get("next").textContent === "Finish unit", "The list goes to a step");
    expect(buttons()[1].getAttribute("aria-current") === "step", "The current step is highlighted");
    expect(buttons()[0].className === "done", "The first step is done");
    const waiting = document.querySelector(".wait");
    expect(waiting?.textContent.includes(instruction.steps[1].title + " (Station 1, Left)"), "The step says what it waits for");
    waiting?.querySelector("button").click();
    expect(document.querySelector(".wait") === null, "The operator can say that it is finished");

    get("place").click();
    choose("Station 3");
    expect(get("panel").textContent.includes("no steps") && get("next").disabled, "A station without steps says so");
    choose("Station 2");
    expect(number() === "Finish \u00b7 Step 1 of 1" && get("title").textContent === instruction.steps[3].title, "Another station has other steps");
    choose("All steps");
    expect(number() === "Finish \u00b7 Step 4 of 4", "All steps can be shown");
    expect(rows() === "step,Finish,step,step,step", "The phase is named only once");
    return wrong;
}

const folder = mkdtempSync(join(tmpdir(), "stations-"));
let wrong;
try {
    cpSync(dirname(resolve(process.argv[2])), folder, { recursive: true });
    appendFileSync(join(folder, "instruction.js"), kDivided);
    wrong = await evaluateIn(
        pathToFileURL(join(folder, "index.html")).href,
        `(async () => {
            while (document.readyState !== "complete") {
                await new Promise((r) => setTimeout(r, 50));
            }
            return (${useIt})();
        })()`,
        ["--window-size=1280,800"],
    );
} finally {
    rmSync(folder, { recursive: true, force: true });
}
wrong.forEach((each) => console.log("WRONG: " + each));
console.log(wrong.length === 0 ? "All good" : "");
process.exitCode = wrong.length === 0 ? 0 : 1;
