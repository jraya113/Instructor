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

/// Opens `url`, evaluates `expression` in it, which can be a promise, and gives its value.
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
        const answer = await new Promise((resolve) => {
            socket.onmessage = (message) => resolve(JSON.parse(message.data));
            socket.send(JSON.stringify({ id: 1, method: "Runtime.evaluate", params: { expression, awaitPromise: true, returnByValue: true } }));
        });
        if (answer.error || answer.result.exceptionDetails) {
            throw new Error(JSON.stringify(answer.error ?? answer.result.exceptionDetails));
        }
        return answer.result.result.value;
    } finally {
        chrome.kill();
        await ended;
        rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
    }
}
