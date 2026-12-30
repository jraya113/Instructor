// Finds out what a device can do with a page that was opened from its own storage. An ordinary script, because browsers
// do not load JavaScript modules from a disk.
"use strict";

const kSecondsForMedia = 10;
const kSpeedTests = [300000, 1000000]; // Triangles: the two limits of docs/browser_viewer.md

const results = {};

/// `good` is true, false, or null while it is not known yet.
function show(name, good, text) {
    results[name] = { good, text };
    const table = document.getElementById("results");
    let row = [...table.rows].find((each) => each.cells[0].textContent === name);
    if (!row) {
        row = table.insertRow();
        row.insertCell().textContent = name;
        row.insertCell();
    }
    row.cells[1].textContent = text;
    row.cells[1].className = good === null ? "" : good ? "yes" : "no";
}

/// Resolves to false when the event does not come in time.
function happens(target, event) {
    return new Promise((resolve) => {
        target.addEventListener(event, () => resolve(true), { once: true });
        target.addEventListener("error", () => resolve(false), { once: true });
        setTimeout(() => resolve(false), kSecondsForMedia * 1000);
    });
}

async function testPicture() {
    const picture = document.getElementById("picture");
    const good = picture.complete ? picture.naturalWidth > 0 : await happens(picture, "load");
    show("Picture", good, good ? "shown" : "missing");
}

async function testVideo() {
    const clip = document.getElementById("clip");
    const plays = happens(clip, "timeupdate");
    clip.play().catch(() => {});
    const good = await plays;
    show("Video", good, good ? "plays" : "does not play" + (clip.error ? " (error " + clip.error.code + ")" : ""));
    if (!good) {
        return;
    }
    clip.pause();
    const jumps = happens(clip, "seeked");
    clip.currentTime = 1;
    const jumped = (await jumps) && Math.abs(clip.currentTime - 1) < 0.2;
    show("Jump in the video", jumped, jumped ? "works" : "does not work");
}

function testSound() {
    const clip = document.getElementById("clip");
    show("Video with sound", null, "tap the button, and listen for a tone");
    document.getElementById("play").addEventListener("click", () => {
        clip.muted = false;
        clip.currentTime = 0;
        clip.play().then(() => show("Video with sound", true, "plays. Did you hear a tone?"), (e) => show("Video with sound", false, e.name));
    });
}

const kVertexShader = `#version 300 es
in vec3 place;
uniform vec4 turn; // Cosine and sine of both angles
uniform vec2 zoom; // For X and Y
out vec3 local;
void main() {
    local = place;
    vec3 p = vec3(turn.x * place.x + turn.y * place.z, place.y, -turn.y * place.x + turn.x * place.z);
    p = vec3(p.x, turn.z * p.y - turn.w * p.z, turn.w * p.y + turn.z * p.z);
    gl_Position = vec4(p.xy * zoom, -p.z * 0.2, 1.0);
}`;

const kFragmentShader = `#version 300 es
precision highp float;
in vec3 local;
out vec4 color;
void main() {
    vec3 normal = normalize(cross(dFdx(local), dFdy(local)));
    color = vec4(vec3(0.68, 0.49, 0.25) * (0.55 + 0.45 * abs(dot(normal, normalize(vec3(0.3, 1.0, 0.5))))), 1.0);
}`;

/// A cube with `perSide` x `perSide` squares on each of its six sides.
function makeCube(perSide) {
    const points = [];
    const corners = [];
    for (let axis = 0; axis < 3; ++axis) {
        for (const side of [-1, 1]) {
            const first = points.length / 3;
            for (let i = 0; i <= perSide; ++i) {
                for (let j = 0; j <= perSide; ++j) {
                    const point = [0, 0, 0];
                    point[axis] = side;
                    point[(axis + 1) % 3] = (2 * i) / perSide - 1;
                    point[(axis + 2) % 3] = (2 * j) / perSide - 1;
                    points.push(...point);
                }
            }
            for (let i = 0; i < perSide; ++i) {
                for (let j = 0; j < perSide; ++j) {
                    const a = first + i * (perSide + 1) + j;
                    const b = a + perSide + 1;
                    corners.push(a, a + 1, b, b, a + 1, b + 1);
                }
            }
        }
    }
    return { points: new Float32Array(points), corners: new Uint32Array(corners) };
}

function compile(gl, type, text) {
    const shader = gl.createShader(type);
    gl.shaderSource(shader, text);
    gl.compileShader(shader);
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
        throw new Error(gl.getShaderInfoLog(shader));
    }
    return shader;
}

class View {
    constructor(canvas) {
        this.canvas = canvas;
        this.yaw = 0.6;
        this.pitch = 0.5;
        this.size = 0.45;
        const gl = canvas.getContext("webgl2");
        if (!gl) {
            throw new Error("no WebGL 2");
        }
        this.gl = gl;
        const program = gl.createProgram();
        gl.attachShader(program, compile(gl, gl.VERTEX_SHADER, kVertexShader));
        gl.attachShader(program, compile(gl, gl.FRAGMENT_SHADER, kFragmentShader));
        gl.linkProgram(program);
        gl.useProgram(program);
        this.turn = gl.getUniformLocation(program, "turn");
        this.zoom = gl.getUniformLocation(program, "zoom");
        this.points = gl.createBuffer();
        this.corners = gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER, this.points);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.corners);
        const place = gl.getAttribLocation(program, "place");
        gl.enableVertexAttribArray(place);
        gl.vertexAttribPointer(place, 3, gl.FLOAT, false, 0, 0);
        gl.enable(gl.DEPTH_TEST);
        this.load(1);
    }

    load(perSide) {
        const gl = this.gl;
        const cube = makeCube(perSide);
        gl.bufferData(gl.ARRAY_BUFFER, cube.points, gl.STATIC_DRAW);
        gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, cube.corners, gl.STATIC_DRAW);
        this.count = cube.corners.length;
    }

    draw() {
        const { gl, canvas } = this;
        canvas.width = canvas.clientWidth * devicePixelRatio;
        canvas.height = canvas.clientHeight * devicePixelRatio;
        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.clearColor(0.87, 0.89, 0.93, 1);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        gl.uniform4f(this.turn, Math.cos(this.yaw), Math.sin(this.yaw), Math.cos(this.pitch), Math.sin(this.pitch));
        gl.uniform2f(this.zoom, (this.size * canvas.height) / canvas.width, this.size);
        gl.drawElements(gl.TRIANGLES, this.count, gl.UNSIGNED_INT, 0);
    }

    /// Reading a point back waits until everything is drawn.
    middle() {
        const pixel = new Uint8Array(4);
        this.gl.readPixels(this.canvas.width / 2, this.canvas.height / 2, 1, 1, this.gl.RGBA, this.gl.UNSIGNED_BYTE, pixel);
        return pixel;
    }
}

function test3D() {
    let view;
    try {
        view = new View(document.getElementById("view"));
        view.draw();
        const pixel = view.middle();
        const good = pixel[0] > pixel[2]; // The block is brown, and the background is blue.
        show("3D", good, good ? "works" : "draws nothing");
    } catch (e) {
        show("3D", false, e.message);
        return null;
    }
    for (const triangles of kSpeedTests) {
        const name = "3D with " + triangles.toLocaleString("en") + " triangles";
        view.load(Math.round(Math.sqrt(triangles / 12)));
        view.draw();
        view.middle();
        const kPictures = 10;
        const start = performance.now();
        for (let i = 0; i < kPictures; ++i) {
            view.yaw += 0.05;
            view.draw();
            view.middle();
        }
        const perSecond = (1000 * kPictures) / Math.max(1, performance.now() - start);
        show(name, perSecond >= 20, Math.round(perSecond) + " pictures per second");
    }
    view.load(1);
    view.draw();
    return view;
}

function testTouch(view) {
    show("Turn with one finger", null, "try it");
    show("Zoom with two fingers", null, "try it");
    const fingers = new Map();
    const distance = () => {
        const [a, b] = [...fingers.values()];
        return Math.hypot(a.x - b.x, a.y - b.y);
    };
    view.canvas.addEventListener("pointerdown", (event) => {
        view.canvas.setPointerCapture(event.pointerId);
        fingers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    });
    view.canvas.addEventListener("pointermove", (event) => {
        const before = fingers.get(event.pointerId);
        if (!before) {
            return;
        }
        const now = { x: event.clientX, y: event.clientY };
        if (fingers.size === 1) {
            view.yaw += (now.x - before.x) * 0.01;
            view.pitch += (now.y - before.y) * 0.01;
            fingers.set(event.pointerId, now);
            show("Turn with one finger", true, "works (" + event.pointerType + ")");
        } else if (fingers.size === 2) {
            const old = distance();
            fingers.set(event.pointerId, now);
            view.size *= distance() / Math.max(1, old);
            show("Zoom with two fingers", true, "works");
        }
        view.draw();
    });
    for (const event of ["pointerup", "pointercancel"]) {
        view.canvas.addEventListener(event, (e) => fingers.delete(e.pointerId));
    }
    window.addEventListener("resize", () => view.draw());
}

async function main() {
    const isOneFile = document.documentElement.dataset.oneFile === "yes";
    show("Opened as", null, (isOneFile ? "one file" : "folder") + ", " + location.protocol);
    const hasData = typeof testData !== "undefined" && testData.steps === 3;
    show("Second script", hasData, hasData ? "loaded" : "missing");
    testSound();
    const view = test3D();
    if (view) {
        testTouch(view);
    }
    document.getElementById("device").textContent = navigator.userAgent + " | " + innerWidth + " x " + innerHeight + " at " + devicePixelRatio;
    await Promise.all([testPicture(), testVideo()]);
    window.testResults = results; // For make_device_test.mjs --check
}

main();
