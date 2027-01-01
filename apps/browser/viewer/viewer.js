// Shows an instruction that src/publish wrote. cmake/BrowserViewer.cmake makes one ordinary script of this file and what it
// imports, because browsers do not load modules from a disk. All texts go in as text and never as HTML.
import { isFinished } from "./answers.js";
import { Feedback } from "./feedback.js";
import { applyLook } from "./look.js";
import { ModelView } from "./model_view.js";
import { questionElement } from "./question.js";

/* global instruction, instructionModel */
{
    const kVersion = 1; // The newest version of instruction.js that this viewer knows
    const kSwipe = 60; // Pixels
    const kScroll = 120;
    const kBeforeNote = { warning: "Warning: ", caution: "Caution: ", check: "Check: " };

    const get = (id) => document.getElementById(id);
    const panel = get("panel");
    const enlarged = get("enlarged");

    const kTurn = 0.05; // For one press of a key, as a share of a half turn, or of the height of the view
    const kZoom = 1.15;

    let position = 0;
    let modelView = null; // Stays null when the browser cannot show 3D. Then there is a picture for each step.
    let isTurning = false; // The arrow keys turn the model and do not change the step.
    let place = null; // Where the operator works: the IDs of the station and the place, and the name. Null for all steps
    let own = instructionSteps(); // The positions of the steps for that place
    const doneSteps = new Set(); // The positions of those left with all checks ticked, and those of others that were seen finished
    const doneChecks = new Map(); // The places of the ticked checks in the notes, by the ID of the step
    const answers = new Map(); // To the checks that ask for more than a tick, by the ID of the step and the place in its notes

    function make(tag, className, ...inside) {
        const element = document.createElement(tag);
        element.className = className;
        element.append(...inside);
        return element;
    }

    /// As Project::StepsAt in src/core. Steps for everyone are at each place.
    function instructionSteps(station = "", at = "") {
        const all = typeof instruction === "undefined" ? [] : instruction.steps;
        const isHere = (each) => !station || !each.station || (each.station === station && (!at || !each.place || each.place === at));
        return [...all.keys()].filter((i) => isHere(all[i]));
    }

    const step = () => instruction.steps[position];
    const feedback = new Feedback({
        step,
        place: () => place,
        newParts: () => (typeof instructionModel === "undefined" ? [] : (instructionModel?.arrivals[position] ?? []).map((i) => instructionModel.parts[i].name)),
        modelView: () => modelView,
    });
    const number = () => own.indexOf(position); // Among the steps for this place, from 0
    const isLast = () => number() + 1 === own.length;

    /// Such as "Station 1, Left side"
    function whereOf(each) {
        const station = instruction.stations?.find((one) => one.id === each.station);
        const at = station?.places.find((one) => one.id === each.place);
        return [station?.name, at?.name].filter((name) => name).join(", ");
    }

    /// The group of steps that the one at this position is in. Undefined without one
    const phaseOf = (i) => instruction.phases?.find((each) => each.id === instruction.steps[i].phase);

    /// The positions of the steps of others that have to be finished before this one
    function waitsFor() {
        const all = (step().after ?? []).map((id) => instruction.steps.findIndex((each) => each.id === id));
        return all.filter((i) => i >= 0 && !doneSteps.has(i));
    }

    const isHeld = () => openChecks() > 0 || waitsFor().length > 0;
    const doneIn = (each) => doneChecks.get(each.id) ?? new Set();
    const asksForMore = (note) => note.kind === "check" && Boolean(note.question);
    const openChecks = () => step().notes.filter((note, i) => note.kind === "check" && !isDone(note, i)).length;
    const isDone = (note, i) => (asksForMore(note) ? isFinished(note.question, answerTo(i)) : doneIn(step()).has(i));

    /// The answer to the check at this place in the notes of the step. Finishing the unit or closing the page forgets it.
    function answerTo(i) {
        const key = JSON.stringify([step().id, i]);
        if (!answers.has(key)) {
            answers.set(key, { value: "", note: "" });
        }
        return answers.get(key);
    }

    /// Such as "2 x Hex bit, 5 mm"
    function counted(count, texts) {
        return (count > 1 ? count + " x " : "") + texts.filter((text) => text).join(", ");
    }

    /// `pages` are the pictures of a drawing, by their numbers. A picture has none.
    function enlarge(source, caption, pages = {}, page = 1) {
        const numbers = Object.keys(pages).map(Number).sort((a, b) => a - b);
        let at = numbers.indexOf(page);
        const show = () => {
            get("enlargedPicture").src = at < 0 ? source : pages[numbers[at]];
            get("page").textContent = "Page " + numbers[at];
            get("previousPage").disabled = at <= 0;
            get("nextPage").disabled = at + 1 >= numbers.length;
        };
        const turn = (by) => () => {
            at += by;
            show();
        };
        get("previousPage").onclick = turn(-1);
        get("nextPage").onclick = turn(1);
        get("pages").hidden = numbers.length < 2;
        get("enlargedPicture").alt = caption;
        get("enlargedCaption").textContent = caption;
        enlarged.classList.remove("near");
        show();
        enlarged.showModal();
    }

    /// The page that the step begins with, or the last one when the drawing has fewer
    function drawingButton(each) {
        const pages = instruction.drawings?.[each.media];
        if (!pages || Object.keys(pages).length === 0) {
            return null;
        }
        const page = pages[each.page ?? 1] ? (each.page ?? 1) : Number(Object.keys(pages).at(-1));
        const button = pictureButton(pages[page], each.caption || "Drawing", () => enlarge(pages[page], each.caption, pages, page));
        button.classList.add("drawing");
        return button;
    }

    function pictureButton(source, caption, open = () => enlarge(source, caption)) {
        const picture = make("img", "");
        picture.src = source;
        picture.alt = caption || "Picture";
        const button = make("button", "picture", picture);
        button.addEventListener("click", open);
        return button;
    }

    function waitElement() {
        const waiting = waitsFor();
        const names = waiting.map((i) => {
            const where = whereOf(instruction.steps[i]);
            return instruction.steps[i].title + (where ? " (" + where + ")" : "");
        });
        const button = make("button", "main", "It is finished");
        button.addEventListener("click", () => {
            waiting.forEach((i) => doneSteps.add(i));
            showStep();
        });
        return make("div", "note caution wait", make("span", "", "Wait until this is finished:\n" + names.join("\n")), button);
    }

    /// The list of the steps, with the current one highlighted
    function showList() {
        const rows = own.flatMap((i, at) => {
            const isDone = doneSteps.has(i);
            const button = make("button", isDone ? "done" : "", (isDone ? "\u2713" : at + 1) + "  " + instruction.steps[i].title);
            if (i === position) {
                button.setAttribute("aria-current", "step");
            }
            button.addEventListener("click", () => choose(i));
            const phase = phaseOf(i);
            const isStart = phase && (at === 0 || phase !== phaseOf(own[at - 1]));
            return isStart ? [make("h3", "phase", phase.name), button] : [button];
        });
        get("steps").replaceChildren(...rows);
        get("steps").querySelector("[aria-current]")?.scrollIntoView({ block: "nearest" });
    }

    /// After a check was done or answered
    function forgetReminder() {
        if (!isHeld()) {
            panel.querySelector(".reminder")?.remove();
        }
    }

    function noteElement(note, place) {
        if (asksForMore(note)) {
            return questionElement(note, answerTo(place), forgetReminder);
        }
        const text = make("span", "", make("span", "kind", kBeforeNote[note.kind] ?? ""), note.text);
        if (note.kind !== "check") {
            return make("div", "note " + note.kind, text);
        }
        const box = make("span", "box");
        box.setAttribute("aria-hidden", "true");
        const button = make("button", "note check", box, text);
        button.setAttribute("role", "checkbox");
        const update = () => {
            const isDone = doneIn(step()).has(place);
            button.setAttribute("aria-checked", isDone);
            box.textContent = isDone ? "\u2713" : "";
            if (isDone) {
                button.classList.remove("missing");
            }
        };
        button.addEventListener("click", () => {
            const done = doneIn(step());
            if (!done.delete(place)) {
                done.add(place);
            }
            doneChecks.set(step().id, done);
            update();
            forgetReminder();
        });
        update();
        return button;
    }

    function toolElement(tool) {
        const item = make("div", "item");
        const source = instruction.media[tool.picture];
        if (source) {
            item.append(pictureButton(source, tool.name));
        }
        item.append(make("span", "", counted(tool.count, [tool.name, tool.setting])));
        return item;
    }

    function attachmentElement(each) {
        const source = instruction.media[each.media];
        const drawing = each.kind === "drawing" ? drawingButton(each) : null;
        if (!drawing && (!source || !["picture", "video", "audio"].includes(each.kind))) {
            return null; // Later versions can have other kinds.
        }
        const figure = make("figure", "");
        if (drawing) {
            figure.append(drawing);
        } else if (each.kind === "picture") {
            figure.append(pictureButton(source, each.caption));
        } else {
            const clip = make(each.kind, "");
            clip.src = source;
            clip.controls = true;
            clip.preload = "metadata";
            clip.playsInline = true;
            clip.addEventListener("error", () => clip.replaceWith(make("p", "", "This browser cannot play " + each.media + ".")));
            figure.append(clip);
        }
        if (each.caption) {
            figure.append(make("figcaption", "", each.caption));
        }
        return figure;
    }

    function showStep() {
        const now = step();
        get("title").textContent = now.title;
        const phase = phaseOf(position);
        const inPhase = make("span", "phase", phase ? phase.name + " \u00b7 " : ""); // A phone has no room for it here.
        get("number").replaceChildren(inPhase, "Step " + (number() + 1) + " of " + own.length);
        get("previous").disabled = number() === 0;
        get("next").disabled = false;
        get("next").textContent = isLast() ? "Finish unit" : "Next";
        showList();
        get("model").alt = now.view ? "The model in this step" : "";
        if (now.view) {
            get("model").src = now.view;
        } else {
            get("model").removeAttribute("src");
        }
        modelView?.showStep(position);
        updateView();

        const parts = now.notes.map(noteElement);
        if (now.notes.some(asksForMore)) {
            parts.push(make("p", "noRecord", "This page does not keep the answers. Use Operator when they have to be recorded."));
        }
        if (waitsFor().length > 0) {
            parts.unshift(waitElement());
        }
        if (instruction.notShown) { // Parts that the model does not have
            parts.unshift(noteElement({ kind: "caution", text: instruction.notShown }));
        }
        if (now.text) {
            parts.push(make("p", "", now.text));
        }
        if (now.hiddenText) { // Otherwise someone could think that these parts are missing.
            parts.push(make("p", "hiddenParts", now.hiddenText));
        }
        if (own[0] === position && instruction.fixtures) { // They have to be there before the work begins.
            parts.push(make("h3", "", "Fixtures"), ...instruction.fixtures.map((name) => make("p", "", name)));
        }
        if (now.tools.length > 0) {
            parts.push(make("h3", "", "Tools"), ...now.tools.map(toolElement));
        }
        if (now.fasteners.length > 0) {
            parts.push(make("h3", "", "Fasteners"));
            parts.push(...now.fasteners.map((each) => make("p", "", counted(each.count, [each.name, each.size, each.torque]))));
        }
        parts.push(...now.attachments.map(attachmentElement).filter((each) => each), ...feedback.sentElements(now));
        panel.replaceChildren(...parts);
        panel.scrollTop = 0;
    }

    function updateView() {
        get("canvas").hidden = !modelView;
        get("modelTools").hidden = !modelView;
        get("model").hidden = Boolean(modelView);
        get("view").hidden = !modelView && !step().view;
        get("play").disabled = !modelView?.canPlay;
        document.body.dataset.shows = modelView ? "3d" : "picture"; // For the tests
    }

    async function start3D() {
        if (typeof instructionModel === "undefined" || !instructionModel) {
            return;
        }
        get("view").hidden = false; // It has no size while it is hidden.
        get("canvas").hidden = false;
        try {
            modelView = await ModelView.create(get("canvas"), instructionModel, () => {
                modelView = null; // Such as when the memory of the graphics card is full
                setTurning(false);
                updateView();
            });
            modelView.showStep(position);
        } catch (e) {
            console.warn("No 3D:", e);
        }
        updateView();
    }

    function setTurning(on) {
        isTurning = on && modelView !== null;
        get("turning").hidden = !isTurning;
    }

    /// The keys for the model. Gives nothing when the key has no meaning there.
    function modelAction({ key, shiftKey }) {
        const ways = { ArrowRight: [1, 0], ArrowLeft: [-1, 0], ArrowDown: [0, 1], ArrowUp: [0, -1] };
        if (!modelView) {
            return undefined;
        }
        if (ways[key] && (shiftKey || isTurning)) {
            const [right, down] = ways[key].map((way) => way * kTurn);
            return () => (shiftKey ? modelView.move(right, down) : modelView.turn(right, down));
        }
        return {
            r: () => setTurning(!isTurning),
            R: () => setTurning(!isTurning),
            Escape: isTurning ? () => setTurning(false) : undefined,
            "+": () => modelView.zoom(kZoom),
            "=": () => modelView.zoom(kZoom), // The same key without Shift
            "-": () => modelView.zoom(1 / kZoom),
            Home: () => modelView.fit(),
        }[key];
    }

    /// Goes to the step at this position. The operator has to make the checks before going on.
    function choose(wanted) {
        if (wanted === undefined || wanted === position) {
            return;
        }
        if (wanted > position && isHeld()) {
            remind();
            return;
        }
        if (wanted > position) {
            doneSteps.add(position);
        }
        position = wanted;
        showStep();
    }

    function remind() {
        const isWaiting = waitsFor().length > 0;
        panel.querySelector(".reminder")?.remove();
        const missing = isWaiting ? [panel.querySelector(".wait button")] : [...panel.querySelectorAll('[aria-checked="false"], [data-open="true"]')];
        const isAsked = missing.some((each) => each.dataset.open);
        panel.prepend(make("p", "reminder", isWaiting ? "This step has to wait for others." : isAsked ? "Answer the checks before you go on." : "Tick the checks before you go on."));
        missing.forEach((each) => each.classList.add("missing"));
        (missing[0].querySelector(".wrong:not([hidden])") ?? missing[0].querySelector("input, button") ?? missing[0]).focus();
    }

    const next = () => choose(own[number() + 1]);
    const previous = () => choose(own[number() - 1]);

    /// Takes back all ticks and answers, and goes to the first step, as in Operator.
    function finishUnit() {
        if (isHeld()) {
            remind();
            return;
        }
        doneSteps.clear();
        doneChecks.clear();
        answers.clear();
        position = own[0];
        showStep();
        const message = make("p", "finished", "The unit is finished. The next one begins here.");
        message.setAttribute("role", "status");
        panel.prepend(message);
    }

    /// The button at the right. Arrow keys and swipes only go to other steps, so that nobody finishes a unit by accident.
    function onNextButton(event) {
        if (!isLast()) {
            next();
        } else if (event.detail <= 1) { // The second click of a double-click was meant for the step before.
            finishUnit();
        }
    }

    /// All that an operator can choose, when the work is divided between stations
    function allPlaces() {
        const all = [];
        for (const station of instruction.stations ?? []) {
            station.places.forEach((at) => all.push({ station: station.id, at: at.id, name: station.name + ", " + at.name }));
            all.push({ station: station.id, at: "", name: station.name + (station.places.length > 0 ? ", all places" : "") });
        }
        return all.length > 0 ? [...all, { station: "", at: "", name: "All steps" }] : [];
    }

    function setPlace(wanted) {
        place = wanted;
        own = instructionSteps(place.station, place.at);
        get("place").textContent = place.name;
        get("place").hidden = false;
        get("places").close();
        if (own.length === 0) {
            sayInstead("There are no steps for this place.");
            return;
        }
        get("view").hidden = false;
        position = own.includes(position) ? position : own[0];
        showStep();
    }

    function startPlaces() {
        const all = allPlaces();
        if (all.length === 0) {
            return;
        }
        get("placeButtons").replaceChildren(
            ...all.map((each) => {
                const button = make("button", "main", each.name);
                button.addEventListener("click", () => setPlace(each));
                return button;
            }),
        );
        get("places").addEventListener("cancel", (event) => place || event.preventDefault()); // The first time, there has to be an answer.
        get("place").addEventListener("click", () => get("places").showModal());
        get("places").showModal();
    }

    function showSteps(on) {
        get("steps").hidden = !on;
        get("list").setAttribute("aria-pressed", on);
    }

    function toggleFullScreen() {
        const change = document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen?.();
        change?.catch(() => {}); // Some browsers do not allow it. The page works without it.
    }

    /// Plays or stops the first clip of the step, or the one that plays already. Without a clip, plays the step.
    function toggleClip() {
        const clips = [...panel.querySelectorAll("video, audio")];
        const clip = clips.find((each) => !each.paused) ?? clips[0];
        if (!clip) {
            modelView?.play();
        } else if (clip.paused) {
            clip.play().catch(() => {});
        } else {
            clip.pause();
        }
    }

    function onKey(event) {
        const at = event.target;
        if (event.ctrlKey || event.altKey || event.metaKey || document.querySelector("dialog[open]") || own.length === 0 || at instanceof HTMLMediaElement || at instanceof HTMLInputElement) {
            return;
        }
        const actions = {
            ArrowRight: next,
            PageDown: next,
            ArrowLeft: previous,
            PageUp: previous,
            ArrowDown: () => panel.scrollBy({ top: kScroll }),
            ArrowUp: () => panel.scrollBy({ top: -kScroll }),
            f: toggleFullScreen,
            F: toggleFullScreen,
        };
        if (!(at instanceof HTMLButtonElement)) {
            actions[" "] = toggleClip; // On a button, it presses the button.
        }
        const action = modelAction(event) ?? actions[event.key];
        if (action) {
            event.preventDefault();
            action();
        }
    }

    function listenForSwipes() {
        let start = null;
        panel.addEventListener("pointerdown", (event) => {
            const needsSwipe = event.target instanceof HTMLMediaElement || event.target instanceof HTMLInputElement; // For its slider or its text
            start = event.pointerType === "mouse" || needsSwipe || !event.isPrimary ? null : event;
        });
        panel.addEventListener("pointercancel", () => (start = null)); // The browser scrolls.
        panel.addEventListener("pointerup", (event) => {
            if (!start || !event.isPrimary) {
                return;
            }
            const right = event.clientX - start.clientX;
            const isSideways = Math.abs(right) > 2 * Math.abs(event.clientY - start.clientY);
            start = null;
            if (isSideways && right < -kSwipe) {
                next();
            } else if (isSideways && right > kSwipe) {
                previous();
            }
        });
    }

    /// Such as when there is nothing to show
    function sayInstead(text) {
        get("steps").replaceChildren();
        panel.replaceChildren(make("p", "", text));
        get("view").hidden = true;
        get("previous").disabled = true;
        get("next").disabled = true;
    }

    function start() {
        get("large").addEventListener("click", () => {
            get("large").setAttribute("aria-pressed", document.documentElement.classList.toggle("large"));
        });
        get("full").addEventListener("click", toggleFullScreen);
        get("full").hidden = !document.fullscreenEnabled;
        if (typeof instruction === "undefined") {
            sayInstead("The file instruction.js is missing. Copy the whole folder, and not only this page.");
            return;
        }
        if (instruction.version > kVersion) {
            sayInstead("This instruction needs a newer viewer. Publish it again.");
            return;
        }
        if (instruction.look) {
            applyLook(instruction.look);
        }
        document.title = instruction.title;
        get("product").textContent = instruction.title;
        if (instruction.steps.length === 0) {
            sayInstead("This instruction has no steps.");
            return;
        }
        get("previous").addEventListener("click", previous);
        get("next").addEventListener("click", onNextButton);
        get("close").addEventListener("click", () => enlarged.close());
        get("closer").addEventListener("click", () => enlarged.classList.toggle("near"));
        enlarged.addEventListener("click", (event) => event.target === enlarged && enlarged.close());
        document.addEventListener("keydown", onKey);
        get("fit").addEventListener("click", () => modelView?.fit());
        get("canvas").addEventListener("dblclick", () => modelView?.fit());
        get("play").addEventListener("click", () => modelView?.play());
        get("list").addEventListener("click", () => showSteps(get("steps").hidden));
        showSteps(window.matchMedia("(min-width: 1000px)").matches); // Smaller screens need the room.
        listenForSwipes();
        showStep();
        startPlaces();
        start3D();
        feedback.start();
    }

    start();
}
