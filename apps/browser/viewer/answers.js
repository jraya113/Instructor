// Judges the answers to what a check of a step asks for, such as a measured value. Does the same as src/checklists, and
// tests/files/answers.json has examples that both are tested with. Two things are missing here: the page does not know the
// gage list of the shop, and a lead cannot release an answer, because the page keeps no record of who did it.

const isBlank = (text) => !/[^ \t\r\n]/.test(text);

/// Reads a number as people type it, as NumberFrom in src/checklists. Null when it is not clear, such as "1,234".
export function numberFrom(typed) {
    let text = typed.replace(/^ +| +$/g, "").replace(/^\+(?!-)/, "");
    const comma = text.indexOf(",");
    if (comma >= 0) {
        if (text.length - comma === 4 && !/^-?0/.test(text)) {
            return null; // The comma can also stand between thousands.
        }
        text = text.replace(",", ".");
    }
    const number = /^-?(\d+\.?\d*|\.\d+)$/.test(text) ? Number(text) : NaN;
    return Number.isFinite(number) ? number : null;
}

/// "19.8 to 20.2 mm", or with one limit "at least 19.8 mm". Empty without limits
export function limitsOf({ min, max, unit }) {
    const after = unit ? " " + unit : "";
    if (min !== undefined && max !== undefined) {
        return min + " to " + max + after;
    }
    if (min === undefined && max === undefined) {
        return "";
    }
    return min !== undefined ? "at least " + min + after : "at most " + max + after;
}

/// Gives the verdict "open", "good" or "bad", and a sentence for the operator, which can be empty.
export function judge(question, value) {
    const aboutGage = question.gage ? "There is no gage list here, so look at the calibration label of " + question.gage + "." : "";
    if (question.kind === "text") {
        return { verdict: isBlank(value) ? "open" : "good", why: "" };
    }
    if (question.kind !== "measure") {
        return { verdict: { ok: "good", "not ok": "bad" }[value] ?? "open", why: aboutGage };
    }
    const number = numberFrom(value);
    if (number === null) {
        return { verdict: "open", why: isBlank(value) ? aboutGage : "Type a clear number, such as 20.1 or 1234." };
    }
    if (number < question.min || number > question.max) { // Never true for a limit that is not there
        return { verdict: "bad", why: "Outside the limits: " + limitsOf(question) + "." };
    }
    return { verdict: "good", why: aboutGage };
}

/// Whether the work may go on with this answer. When it is not OK, it needs a note, or it stops the work.
export function isFinished(question, { value, note }) {
    const { verdict } = judge(question, value);
    return verdict === "good" || (verdict === "bad" && !question.stop && !isBlank(note));
}
