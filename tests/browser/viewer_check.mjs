// Opens a published instruction from the disk in Chrome or Edge, and uses it like an operator.
//   node tests/browser/viewer_check.mjs <index.html or one file>
// The instruction needs the steps of the sample, samples/shaft_support.winst.
import { resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

/// Runs in the page. Gives what is wrong.
async function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const key = (name) => (document.activeElement ?? document.body).dispatchEvent(new KeyboardEvent("keydown", { key: name, bubbles: true }));
    const number = () => get("number").textContent;
    const swipe = (from, to) => {
        const send = (type, x) => get("panel").dispatchEvent(new PointerEvent(type, { clientX: x, clientY: 200, isPrimary: true, pointerType: "touch", bubbles: true }));
        send("pointerdown", from);
        send("pointerup", to);
    };
    /// Ticks all checks of the step.
    const tick = () => document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());

    const count = instruction.steps.length;
    expect(count === 4, "The sample has 4 steps");
    expect(number() === "Step 1 of 4" && get("previous").disabled, "It starts with the first step");
    expect(get("title").textContent === instruction.steps[0].title, "The title is there");

    let refused = 0;
    for (let i = 1; i < count; ++i) {
        if (document.querySelector('[aria-checked="false"]')) {
            get("next").click();
            expect(number() === `Step ${i} of 4`, "Open checks hold the operator back");
            expect(document.querySelector(".reminder") !== null, "The page says why");
            expect(document.activeElement.classList.contains("missing"), "The first open check is chosen");
            ++refused;
            tick();
            expect(document.querySelector(".reminder") === null, "The reminder goes away");
        }
        [() => get("next").click(), () => key("ArrowRight"), () => swipe(400, 200)][i - 1]();
        expect(number() === `Step ${i + 1} of 4`, `Way ${i} of going on works`);
    }
    expect(refused > 0, "The sample has a check");
    expect(get("next").disabled, "The last step has no next one");
    expect(panel.textContent.includes("Oil can"), "The tools are there");
    swipe(200, 400);
    key("PageUp");
    expect(number() === "Step 2 of 4", "Going back works");
    key("ArrowRight");
    expect(document.querySelector('[aria-checked="true"]') !== null, "The tick is still there");

    const views = instruction.steps.map((each) => each.view).filter((each) => each);
    if (views.length > 0) {
        expect(new Set(views).size === count, "Each step has its own picture of the model");
        expect(get("model").naturalWidth > 0, "The picture of the model is shown");
    }

    get("large").click();
    expect(getComputedStyle(document.body).fontSize === "30px", "Large text works");
    let isForbidden = false;
    document.addEventListener("securitypolicyviolation", () => (isForbidden = true));
    await fetch("https://example.invalid/").catch(() => {});
    await new Promise((r) => setTimeout(r, 100));
    expect(isForbidden, "The page itself forbids to contact others");
    return wrong;
}

const page = pathToFileURL(resolve(process.argv[2])).href;
const wrong = await evaluateIn(
    page,
    `(async () => {
        while (document.readyState !== "complete") {
            await new Promise((r) => setTimeout(r, 50));
        }
        return (${useIt})();
    })()`,
);
wrong.forEach((each) => console.log("WRONG: " + each));
console.log(wrong.length === 0 ? "All good" : "");
process.exitCode = wrong.length === 0 ? 0 : 1;
