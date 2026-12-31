// Shows an instruction that src/publish wrote. cmake/BrowserViewer.cmake makes one ordinary script of this file and what it
// imports, because browsers do not load modules from a disk. All texts go in as text and never as HTML.
import { ModelView } from "./model_view.js";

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
    const doneChecks = new Map(); // The places of the ticked checks in the notes, by the ID of the step

    function make(tag, className, ...inside) {
        const element = document.createElement(tag);
        element.className = className;
        element.append(...inside);
        return element;
    }

    const step = () => instruction.steps[position];
    const doneIn = (each) => doneChecks.get(each.id) ?? new Set();
    const openChecks = () => step().notes.filter((note, i) => note.kind === "check" && !doneIn(step()).has(i)).length;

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

    function noteElement(note, place) {
        const text = make("span", "", (kBeforeNote[note.kind] ?? "") + note.text);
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
            if (openChecks() === 0) {
                panel.querySelector(".reminder")?.remove();
            }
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
        get("number").textContent = "Step " + (position + 1) + " of " + instruction.steps.length;
        get("previous").disabled = position === 0;
        get("next").disabled = position + 1 === instruction.steps.length;
        get("model").alt = now.view ? "The model in this step" : "";
        if (now.view) {
            get("model").src = now.view;
        } else {
            get("model").removeAttribute("src");
        }
        modelView?.showStep(position);
        updateView();

        const parts = now.notes.map(noteElement);
        if (now.text) {
            parts.push(make("p", "", now.text));
        }
        if (now.tools.length > 0) {
            parts.push(make("h3", "", "Tools"), ...now.tools.map(toolElement));
        }
        if (now.fasteners.length > 0) {
            parts.push(make("h3", "", "Fasteners"));
            parts.push(...now.fasteners.map((each) => make("p", "", counted(each.count, [each.name, each.size, each.torque]))));
        }
        parts.push(...now.attachments.map(attachmentElement).filter((each) => each));
        panel.replaceChildren(...parts);
        panel.scrollTop = 0;
    }

    function updateView() {
        get("canvas").hidden = !modelView;
        get("modelTools").hidden = !modelView;
        get("model").hidden = Boolean(modelView);
        get("view").hidden = !modelView && !step().view;
        get("play").disabled = !modelView || modelView.arriving.length === 0;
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

    function goTo(wanted) {
        if (wanted >= 0 && wanted < instruction.steps.length && wanted !== position) {
            position = wanted;
            showStep();
        }
    }

    /// The operator has to make the checks before going on.
    function next() {
        if (openChecks() === 0) {
            goTo(position + 1);
            return;
        }
        if (!panel.querySelector(".reminder")) {
            panel.prepend(make("p", "reminder", "Tick the checks before you go on."));
        }
        const missing = [...panel.querySelectorAll('[aria-checked="false"]')];
        missing.forEach((each) => each.classList.add("missing"));
        missing[0].focus();
    }

    const previous = () => goTo(position - 1);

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
        if (event.ctrlKey || event.altKey || event.metaKey || enlarged.open || at instanceof HTMLMediaElement) {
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
            const isOnClip = event.target instanceof HTMLMediaElement; // It has a slider.
            start = event.pointerType === "mouse" || isOnClip || !event.isPrimary ? null : event;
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

    function sayInstead(text) {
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
        document.title = instruction.title;
        get("product").textContent = instruction.title;
        if (instruction.steps.length === 0) {
            sayInstead("This instruction has no steps.");
            return;
        }
        get("previous").addEventListener("click", previous);
        get("next").addEventListener("click", next);
        get("close").addEventListener("click", () => enlarged.close());
        get("closer").addEventListener("click", () => enlarged.classList.toggle("near"));
        enlarged.addEventListener("click", (event) => event.target === enlarged && enlarged.close());
        document.addEventListener("keydown", onKey);
        get("fit").addEventListener("click", () => modelView?.fit());
        get("canvas").addEventListener("dblclick", () => modelView?.fit());
        get("play").addEventListener("click", () => modelView?.play());
        listenForSwipes();
        showStep();
        start3D();
    }

    start();
}
