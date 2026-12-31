// Runs Chrome or Edge without a window, through its debugging connection. Needs no packages.
import { spawn } from "node:child_process";
import { existsSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const kPlaces = [
    process.env.CHROME,
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "/usr/bin/google-chrome",
    "/usr/bin/chromium",
];

/// On a busy computer, Chrome still shows its empty first page for a while.
async function openedPage(port) {
    for (let i = 0; i < 200; ++i) {
        const pages = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
        const page = pages.find((each) => each.type === "page" && each.url !== "about:blank" && each.url !== "");
        if (page) {
            return page;
        }
        await new Promise((resolve) => setTimeout(resolve, 100));
    }
    throw new Error("Chrome did not open the page.");
}

/// Gives a function that evaluates an expression in the page and gives its value.
function evaluatorFor(socket) {
    let last = 0;
    return (expression) =>
        new Promise((resolve, reject) => {
            const id = ++last;
            const receive = (message) => {
                const answer = JSON.parse(message.data);
                if (answer.id !== id) {
                    return;
                }
                socket.removeEventListener("message", receive);
                if (answer.error || answer.result.exceptionDetails) {
                    reject(new Error(JSON.stringify(answer.error ?? answer.result.exceptionDetails)));
                } else {
                    resolve(answer.result.result.value);
                }
            };
            socket.addEventListener("message", receive);
            socket.send(JSON.stringify({ id, method: "Runtime.evaluate", params: { expression, awaitPromise: true, returnByValue: true } }));
        });
}

/// Chrome may give the address of the page while its empty first document is still there. That one is complete too.
async function untilLoaded(evaluate) {
    for (let i = 0; i < 200; ++i) {
        if (await evaluate(`location.href !== "about:blank" && document.readyState === "complete"`)) {
            return;
        }
        await new Promise((resolve) => setTimeout(resolve, 100));
    }
    throw new Error("The page did not load.");
}

/// Helpers of Chrome write into the profile for a moment after Chrome itself has ended, so a folder can fill again while
/// it is being removed. That says nothing about the page. What is still there in the end is left to the system.
async function removeProfile(folder) {
    for (let i = 0; i < 25; ++i) {
        try {
            rmSync(folder, { recursive: true, force: true });
            return;
        } catch {
            await new Promise((resolve) => setTimeout(resolve, 200));
        }
    }
    console.warn("Not removed: " + folder);
}

/// Opens `url`, waits until it is loaded, evaluates `expression` in it, which can be a promise, and gives its value.
export async function evaluateIn(url, expression, flags = []) {
    const browser = kPlaces.find((place) => place && existsSync(place));
    if (!browser) {
        throw new Error("Chrome was not found. Set CHROME to its path.");
    }
    const profile = mkdtempSync(join(tmpdir(), "device-test-")); // Never the profile of the user
    const chrome = spawn(browser, ["--headless=new", "--remote-debugging-port=0", "--no-first-run", `--user-data-dir=${profile}`, ...flags, url]);
    const ended = new Promise((resolve) => chrome.once("exit", resolve));
    try {
        const port = await new Promise((resolve, reject) => {
            let text = "";
            chrome.stderr.on("data", (data) => {
                text += data;
                const found = text.match(/ws:\/\/[^:]+:(\d+)\//);
                if (found) {
                    resolve(found[1]);
                }
            });
            chrome.once("error", reject);
            chrome.once("exit", () => reject(new Error("Chrome ended: " + text)));
        });
        const socket = new WebSocket((await openedPage(port)).webSocketDebuggerUrl);
        await new Promise((resolve, reject) => {
            socket.onopen = resolve;
            socket.onerror = () => reject(new Error("No connection to Chrome"));
        });
        const evaluate = evaluatorFor(socket);
        await untilLoaded(evaluate);
        return await evaluate(expression);
    } finally {
        chrome.kill();
        await ended;
        await removeProfile(profile);
    }
}
