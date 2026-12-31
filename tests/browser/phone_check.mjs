// Uses the page for taking pictures in Chrome or Edge, with a small server in place of Author's.
//   node tests/browser/phone_check.mjs
import { readFileSync } from "node:fs";
import { createServer } from "node:http";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

const page = readFileSync(new URL("../../apps/browser/phone/phone.html", import.meta.url));
const setup = { title: "Pump <1>", steps: [{ id: "a", name: "1. Base" }, { id: "b", name: "2. Cover" }], chosen: "b", largestFile: 5000000 };
const received = [];
let refusals = 1; // The first video is refused once.

const server = createServer(async (request, response) => {
    const url = new URL(request.url, "http://localhost");
    if (request.method === "GET") {
        const isSetup = url.pathname === "/code/setup.json";
        response.writeHead(200, { "Content-Type": isSetup ? "application/json" : "text/html" });
        response.end(isSetup ? JSON.stringify(setup) : page);
        return;
    }
    const parts = [];
    for await (const part of request) {
        parts.push(part);
    }
    const body = Buffer.concat(parts);
    if (body[0] !== 0xff && refusals-- > 0) {
        response.writeHead(415).end("Not this one.");
        return;
    }
    received.push({ path: url.pathname, step: url.searchParams.get("step"), body });
    response.end();
});
await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));

/// Runs in the page. Gives what is wrong.
async function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const until = async (isSo) => {
        for (let i = 0; i < 100 && !isSo(); ++i) {
            await new Promise((resolve) => setTimeout(resolve, 50));
        }
        return isSo();
    };
    const choose = (id, ...files) => {
        const list = new DataTransfer();
        files.forEach((each) => list.items.add(each));
        get(id).files = list.files;
        get(id).dispatchEvent(new Event("change"));
    };
    const line = () => get("files").firstElementChild;

    expect(await until(() => !get("work").hidden), "The buttons appear");
    expect(get("title").textContent === 'Pictures for "Pump <1>"', "The title is there, as text");
    expect(get("step").value === "b", "The step from Author is chosen");
    expect(get("picture").accept === "image/jpeg" && get("picture").getAttribute("capture") === "environment", "The camera at the back opens");
    expect(!get("picture").disabled && get("picture").nextElementSibling.offsetHeight >= 48, "The button is large enough for a finger");

    const canvas = document.createElement("canvas");
    canvas.width = 4000;
    canvas.height = 3000;
    canvas.getContext("2d").fillRect(0, 0, 4000, 3000);
    const photo = await new Promise((resolve) => canvas.toBlob(resolve, "image/png"));
    choose("picture", new File([photo], "large.png", { type: "image/png" }));
    expect(await until(() => line().textContent.endsWith("sent")), "The picture is sent: " + line().textContent);
    expect(line().textContent.includes("Picture for 2. Cover"), "The list names the step");

    get("step").value = "a";
    choose("video", new File(["0000ftypisom"], "clip.mp4", { type: "video/mp4" }));
    expect(await until(() => line().querySelector("button")), "A refused file can be sent again");
    expect(line().textContent.includes("Not this one."), "The page says why it was refused");
    line().querySelector("button").click();
    expect(await until(() => line().textContent.endsWith("sent")), "The second try works: " + line().textContent);

    choose("ready", new File([new Uint8Array(5000001)], "long.mp4", { type: "video/mp4" }));
    expect(await until(() => line().className === "failed"), "Files that are too large are not sent");
    return wrong;
}

let wrong;
try {
    wrong = await evaluateIn(`http://127.0.0.1:${server.address().port}/code/`, `(${useIt})()`);
} finally {
    server.close();
    server.closeAllConnections();
}
/// Width and height from the header of a JPEG file
function sizeOf(jpeg) {
    for (let at = 2; at + 9 < jpeg.length; at += 2 + jpeg.readUInt16BE(at + 2)) {
        if (jpeg[at + 1] === 0xc0 || jpeg[at + 1] === 0xc2) {
            return `${jpeg.readUInt16BE(at + 7)} x ${jpeg.readUInt16BE(at + 5)}`;
        }
    }
    return "no JPEG";
}
if (received.length !== 2) {
    wrong.push(`2 files should have arrived, not ${received.length}`);
} else {
    const [picture, video] = received;
    if (picture.step !== "b" || sizeOf(picture.body) !== "2560 x 1920") {
        wrong.push(`The picture arrives as a smaller JPEG, but it is ${sizeOf(picture.body)} for step ${picture.step}`);
    }
    if (video.step !== "a" || video.path !== "/code/files" || video.body.toString() !== "0000ftypisom") {
        wrong.push("The video arrives unchanged, for the other step");
    }
}
wrong.forEach((each) => console.log("WRONG: " + each));
console.log(wrong.length === 0 ? "All good" : "");
process.exitCode = wrong.length === 0 ? 0 : 1;
