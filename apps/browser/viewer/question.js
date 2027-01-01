// A check of a step that asks for more than a tick: a measured value, a text, or OK and not OK. Like ChecklistQuestion.qml
// in Operator.
import { isFinished, judge, limitsOf } from "./answers.js";

const kStops = "The work stops here until this is OK. A lead can only release it in Operator.";

function make(tag, className, text = "") {
    const element = document.createElement(tag);
    element.className = className;
    element.textContent = text; // Never as HTML
    return element;
}

function makeField(className, name, hint, value, onInput) {
    const field = make("input", className);
    field.value = value;
    field.placeholder = hint;
    field.autocomplete = "off";
    field.setAttribute("aria-label", name);
    field.addEventListener("input", () => onInput(field.value));
    field.addEventListener("keydown", (event) => event.key === "Enter" && field.blur()); // Closes the keyboard of a tablet.
    return field;
}

/// `answer` has the `value` and the `note` that the operator gave before, and gets the new ones. Calls `changed` after each.
export function questionElement({ text, question }, answer, changed) {
    const limits = limitsOf(question);
    const isMeasure = question.kind === "measure";
    const box = make("div", "note question");
    const controls = make("div", "controls");
    const why = make("p", "why");
    why.setAttribute("role", "status");
    const stops = make("p", "why", kStops);
    const note = makeField("wrong", "What is wrong?", "What is wrong?", answer.note, (typed) => {
        answer.note = typed;
        update();
        changed();
    });
    const setValue = (value) => {
        answer.value = value;
        update();
        changed();
    };

    const buttons = [];
    if (isMeasure || question.kind === "text") {
        const field = makeField("value", [text, limits].join(" "), isMeasure ? "Number" : "Type here", answer.value, setValue);
        // The keyboard for numbers has no minus on some phones.
        field.inputMode = isMeasure && question.min >= 0 ? "decimal" : "text";
        controls.append(field, make("span", "", question.unit ?? ""));
    } else {
        for (const [value, name] of [["ok", "OK"], ["not ok", "Not OK"]]) {
            const button = make("button", "", name);
            button.addEventListener("click", () => setValue(value));
            buttons.push([button, value]);
            controls.append(button);
        }
    }

    function update() {
        const judgement = judge(question, answer.value);
        box.dataset.verdict = judgement.verdict;
        box.dataset.open = !isFinished(question, answer);
        why.textContent = judgement.why;
        stops.hidden = judgement.verdict !== "bad" || !question.stop;
        note.hidden = judgement.verdict !== "bad" || question.stop;
        buttons.forEach(([button, value]) => button.setAttribute("aria-pressed", value === answer.value));
        if (isFinished(question, answer)) {
            box.classList.remove("missing");
        }
    }

    const words = make("p", "", "Check: " + text);
    const details = [limits, isMeasure && question.gage ? "Measure with " + question.gage : ""].filter((each) => each);
    box.append(words, make("p", "limits", details.join("\n")), controls, why, stops, note);
    update();
    return box;
}
