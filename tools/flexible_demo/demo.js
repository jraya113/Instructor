// The demo page: three assemblies with one flexible part each. The bending itself is in flexible.js.
import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import * as flex from "./flexible.js";

const $ = (id) => document.getElementById(id);
const gray = () => new THREE.MeshStandardMaterial({ color: 0x9aa7ab, roughness: 0.6, metalness: 0.1 });
const dark = () => new THREE.MeshStandardMaterial({ color: 0x4d5a5f, roughness: 0.6 });
const orange = () => new THREE.MeshStandardMaterial({ color: 0xe8590c, roughness: 0.55, side: THREE.DoubleSide });

function box(size, at, material = gray()) {
    const mesh = new THREE.Mesh(new THREE.BoxGeometry(...size), material);
    mesh.position.set(...at);
    return mesh;
}

function roundedRectangle(w, h, r) {
    const s = new THREE.Shape();
    s.absarc(w / 2 - r, h / 2 - r, r, 0, Math.PI / 2);
    s.absarc(-w / 2 + r, h / 2 - r, r, Math.PI / 2, Math.PI);
    s.absarc(-w / 2 + r, -h / 2 + r, r, Math.PI, 1.5 * Math.PI);
    s.absarc(w / 2 - r, -h / 2 + r, r, 1.5 * Math.PI, 2 * Math.PI);
    s.closePath();
    return s;
}

function cable() {
    const installed = flex.smooth([[-130, -40, 16], [-100, -40, 16], [-55, -36, 9], [0, 8, 9], [55, 48, 9], [100, 50, 16], [130, 50, 16]]);
    // The program only gets these triangles, as from a CAD file. It finds the line in the middle by itself.
    const triangles = flex.refined(flex.pulled(flex.framed(installed), flex.circle(4)), 5);
    const line = flex.middleLine(triangles, 90);
    const total = flex.lengthOf(line);
    const shape = (points) => flex.framed(flex.evenly(points, 90, total));
    const coil = Array.from({ length: 160 }, (_, i) => [-60 + 34 * Math.cos(i / 22 + 3), -20 + 34 * Math.sin(i / 22 + 3), 85 + i / 9]);
    const rigid = new THREE.Group();
    rigid.add(box([360, 200, 10], [0, 0, -5]), box([36, 44, 32], [-154, -40, 16], dark()), box([36, 44, 32], [154, 50, 16], dark()));
    for (const [x, y, turn] of [[-55, -36, 0.25], [55, 48, 0.35]]) {
        const clip = new THREE.Group();
        for (const side of [-1, 1]) clip.add(box([12, 3, 15], [0, side * 6.2, 7.5], dark()));
        clip.add(box([12, 15, 4], [0, 0, 2], dark()));
        clip.position.set(x, y, 0);
        clip.rotation.z = turn;
        rigid.add(clip);
    }
    const plugs = [0, 1].map(() => {
        const plug = new THREE.Mesh(new THREE.CylinderGeometry(7, 7, 20, 24), dark());
        plug.geometry.rotateZ(-Math.PI / 2);
        rigid.add(plug);
        return plug;
    });
    return {
        name: "Cable", triangles, rest: flex.framed(line), rigid, look: [20, -330, 270], target: [0, 0, 25],
        move: ({ points, frames }) => plugs.forEach((plug, i) => {
            const k = i === 0 ? 0 : points.length - 1;
            plug.position.set(...points[k]);
            plug.quaternion.set(...frames[k]);
        }),
        numbers: (points) => `Cable length ${flex.lengthOf(points).toFixed(0)} mm. Tightest bend now: ${flex.tightestBend(points).toFixed(0)} mm radius.`,
        stages: [
            { name: "Loose", text: "The cable comes coiled, as it is delivered.", shape: shape(coil) },
            { name: "First plug in", text: "One end is held in its place. The other end is still free.", shape: shape(flex.smooth([[-130, -40, 16], [-100, -40, 16], [-55, -58, 22], [-5, -80, 14], [45, -74, 16], [80, -66, 40], [100, -60, 85], [104, -58, 130]])) },
            { name: "In the clips", text: "The cable follows its way through the clips, and the second end still sticks up.", shape: shape(flex.smooth([[-130, -40, 16], [-100, -40, 16], [-55, -36, 9], [0, 8, 9], [55, 48, 9], [84, 58, 24], [98, 64, 60], [100, 66, 110]])) },
            { name: "Second plug in", text: "The installed shape, as it is in the 3D model.", shape: flex.framed(line) }
        ]
    };
}

function insulation() {
    const across = [0, 1, 0];
    const height = 75;
    const middle = 24.4;
    const gap = 0.03;
    const installed = Array.from({ length: 61 }, (_, i) => {
        const a = 1.5 * Math.PI - gap - ((2 * Math.PI - 2 * gap) * i) / 60; // Over the top, open at the bottom
        return [middle * Math.cos(a), 0, height + middle * Math.sin(a)];
    });
    const triangles = flex.refined(flex.pulled(flex.framed(installed, { across }), [[-85, -4], [85, -4], [85, 4], [-85, 4]]), 4, across);
    const line = flex.middleLine(triangles, 60, across);
    const total = flex.lengthOf(line);
    const arc = (radius, x, top) => {
        const half = total / 2 / radius;
        const points = Array.from({ length: 121 }, (_, i) => {
            const a = -half + (2 * half * i) / 120;
            return [x + radius * Math.sin(a), 0, top - radius + radius * Math.cos(a)];
        });
        return flex.framed(flex.evenly(points, 60, total), { across });
    };
    const rigid = new THREE.Group();
    const pipe = new THREE.Mesh(new THREE.CylinderGeometry(20, 20, 300, 64), new THREE.MeshStandardMaterial({ color: 0xb87333, metalness: 0.45, roughness: 0.4 }));
    pipe.position.set(0, 0, height);
    rigid.add(pipe, box([300, 320, 10], [0, 0, -5]));
    for (const y of [-125, 125]) rigid.add(box([26, 16, 56], [0, y, 28], dark()));
    return {
        name: "Insulation", triangles, across, rest: flex.framed(line, { across }), rigid, held: 0.5, look: [240, -330, 230], target: [0, 0, 80],
        numbers: (points) => `Width of the sheet ${flex.lengthOf(points).toFixed(0)} mm. Tightest bend now: ${flex.tightestBend(points) > 5000 ? "flat" : `${flex.tightestBend(points).toFixed(0)} mm radius`}.`,
        stages: [
            { name: "Flat", text: "The model only has the insulation around the pipe. The flat sheet is calculated from it.", shape: arc(1e5, 0, 175) },
            { name: "On the pipe", text: "The sheet lies on the pipe and starts to bend.", shape: arc(110, 0, height + middle) },
            { name: "Half around", text: "Both sides go down around the pipe.", shape: arc(40, 0, height + middle) },
            { name: "Closed", text: "The installed shape, as it is in the 3D model.", shape: flex.framed(line, { across }) }
        ]
    };
}

function gasket() {
    const count = 140;
    const outline = roundedRectangle(170, 110, 24);
    const start = 30; // The ends of the cord meet on a straight side, not in a corner.
    const flat = outline.getSpacedPoints(600).slice(0, -1).map((p) => [p.x, p.y, 12]);
    const turned = [...flat.slice(start), ...flat.slice(0, start)];
    const line = flex.evenly([...turned, turned[0]], count);
    const total = flex.lengthOf(line);
    const rest = flex.framed(line, { closed: true });
    // 5 mm wide and 4 mm high when it is squeezed. Round on top.
    const section = [[-2.5, -2], [2.5, -2], [2.5, 0.2], [2, 1.2], [1.1, 1.8], [0, 2], [-1.1, 1.8], [-2, 1.2], [-2.5, 0.2]];
    const triangles = flex.refined(flex.pulled(rest, section, { closed: true }), 6);
    // A part that is lifted needs more length. So it moves inward until the cord is as long as before.
    const fitted = (make) => {
        let [low, high] = [0.4, 1];
        for (let i = 0; i < 40; ++i) {
            const k = (low + high) / 2;
            if (flex.lengthOf(make(k)) > total) high = k;
            else low = k;
        }
        return flex.framed(flex.evenly(make(low), count, flex.lengthOf(make(low))), { closed: true });
    };
    const wave = (k) => line.map(([x, y], i) => [x * k, y * k, 80 + 9 * Math.sin((6 * Math.PI * i) / count)]);
    const half = (k) => line.map(([x, y]) => {
        const free = Math.max(0, x + 35);
        const lift = 55 * (free / 120) ** 2;
        return [x < -35 ? x : -35 + free * k, y, 12 + lift];
    });
    const rigid = new THREE.Group();
    const plate = (shape, holes, depth, z, material) => {
        shape.holes = holes;
        const mesh = new THREE.Mesh(new THREE.ExtrudeGeometry(shape, { depth, bevelEnabled: false, curveSegments: 16 }), material);
        mesh.position.z = z;
        return mesh;
    };
    const cover = plate(roundedRectangle(230, 170, 14), [], 10, 0, new THREE.MeshStandardMaterial({ color: 0x9aa7ab, transparent: true, opacity: 0.45, roughness: 0.4 }));
    rigid.add(plate(roundedRectangle(230, 170, 14), [], 10, 0, gray()), plate(roundedRectangle(230, 170, 14), [roundedRectangle(176, 116, 27)], 4, 10, gray()), plate(roundedRectangle(164, 104, 21), [], 4, 10, gray()), cover);
    return {
        name: "Gasket", triangles, rest, rigid, closed: true, floor: -2, look: [60, -260, 220], target: [0, 0, 32],
        move: (_, { cover: z }) => (cover.position.z = z),
        numbers: (_, { squeeze }) => `Height of the seal ${(4 * squeeze).toFixed(1)} mm. Squeezed by ${((1 - squeeze / 1.35) * 100).toFixed(0)}% of its free height.`,
        stages: [
            { name: "Loose", text: "The seal is a soft cord, still uneven, and higher than its groove.", shape: fitted(wave), squeeze: 1.35, cover: 190 },
            { name: "First side in", text: "One side is pressed into the groove, and the other is still up.", shape: fitted(half), squeeze: 1.35, cover: 150 },
            { name: "In the groove", text: "All of the seal is in, and it stands out of the groove.", shape: rest, squeeze: 1.35, cover: 90 },
            { name: "Cover on", text: "The cover squeezes the seal to the height that it has in the 3D model.", shape: rest, squeeze: 1, cover: 14 }
        ]
    };
}

{
    const renderer = new THREE.WebGLRenderer({ canvas: $("view"), antialias: true, alpha: true });
    const camera = new THREE.PerspectiveCamera(32, 1, 5, 4000);
    camera.up.set(0, 0, 1);
    const scene = new THREE.Scene();
    scene.add(new THREE.HemisphereLight(0xffffff, 0x8a9296, 2.1), camera);
    const sun = new THREE.DirectionalLight(0xffffff, 2);
    sun.position.set(-150, -200, 400);
    scene.add(sun);
    const controls = new OrbitControls(camera, $("view"));
    controls.addEventListener("change", draw);

    const makers = [cable, insulation, gasket];
    const names = ["Cable", "Insulation", "Gasket"];
    const ready = [];
    let part = null;
    let at = 0;
    let moving = 0;

    function prepare(i) {
        if (ready[i]) return ready[i];
        const made = makers[i]();
        const corners = made.triangles.flat();
        made.ties = flex.bind(corners, made.rest, made.across);
        const geometry = new THREE.BufferGeometry();
        made.positions = new THREE.BufferAttribute(new Float32Array(corners.length * 3), 3);
        made.normals = new THREE.BufferAttribute(new Float32Array(corners.length * 3), 3);
        geometry.setAttribute("position", made.positions);
        geometry.setAttribute("normal", made.normals);
        const mesh = new THREE.Mesh(geometry, orange());
        mesh.frustumCulled = false;
        made.group = new THREE.Group();
        made.group.add(made.rigid, mesh);
        return (ready[i] = made);
    }

    function draw() {
        renderer.render(scene, camera);
    }

    function show(value) {
        at = value;
        const i = Math.min(part.stages.length - 2, Math.floor(at));
        const t = at - i;
        const eased = t * t * (3 - 2 * t);
        const [a, b] = [part.stages[i], part.stages[i + 1]];
        const now = { squeeze: 1, cover: 0 };
        for (const key of ["squeeze", "cover"]) if (key in a) now[key] = a[key] * (1 - eased) + b[key] * eased;
        const shape = flex.between(a.shape, b.shape, eased, { held: part.held ?? 0, bothEnds: part.closed });
        flex.bent(part.ties, shape, part.positions.array, part.normals.array, { squeeze: now.squeeze, floor: part.floor });
        part.positions.needsUpdate = part.normals.needsUpdate = true;
        part.move?.(shape, now);
        const nearest = Math.round(at);
        $("caption").innerHTML = "<b></b><span></span>";
        $("caption").firstChild.textContent = part.stages[nearest].name;
        $("caption").lastChild.textContent = part.stages[nearest].text;
        $("numbers").textContent = part.numbers(shape.points, now);
        [...$("marks").children].forEach((mark, k) => (k === nearest ? mark.setAttribute("aria-current", "step") : mark.removeAttribute("aria-current")));
        $("at").value = at;
        draw();
    }

    function stop() {
        cancelAnimationFrame(moving);
        moving = 0;
        $("play").textContent = "Play";
    }

    /// Goes to a stage with 1.6 seconds for each, and a short rest at each
    function play(to) {
        stop();
        if (matchMedia("(prefers-reduced-motion: reduce)").matches) return show(to);
        if (to > at) $("play").textContent = "Pause";
        const from = at;
        const begin = performance.now();
        const step = (time) => {
            const passed = Math.max(0, time - begin) / 1600;
            const way = Math.abs(to - from);
            const whole = Math.floor(passed / 1.25);
            const gone = Math.min(way, whole + Math.min(1, passed - whole * 1.25));
            show(from + Math.sign(to - from) * gone);
            if (gone < way) moving = requestAnimationFrame(step);
            else stop();
        };
        moving = requestAnimationFrame(step);
    }

    function place() {
        const { clientWidth: w, clientHeight: h } = $("view").parentElement;
        renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
        renderer.setSize(w, h, false);
        camera.aspect = w / h;
        camera.updateProjectionMatrix();
        draw();
    }

    function choose(i) {
        stop();
        if (part) scene.remove(part.group);
        part = prepare(i);
        scene.add(part.group);
        [...$("parts").children].forEach((button, k) => button.setAttribute("aria-pressed", k === i));
        $("marks").replaceChildren(...part.stages.map((stage, k) => {
            const button = document.createElement("button");
            button.textContent = stage.name;
            button.addEventListener("click", () => { stop(); show(k); });
            return button;
        }));
        controls.target.set(...part.target);
        const far = Math.max(1, 1.5 / camera.aspect); // A narrow screen needs more distance.
        camera.position.set(...part.look).sub(controls.target).multiplyScalar(1.35 * far).add(controls.target);
        controls.update();
        show(0);
        play(part.stages.length - 1);
    }

    names.forEach((name, i) => {
        const button = document.createElement("button");
        button.textContent = name;
        button.addEventListener("click", () => choose(i));
        $("parts").append(button);
    });
    $("play").addEventListener("click", () => {
        if (moving) return stop();
        if (at >= part.stages.length - 1) show(0);
        play(part.stages.length - 1);
    });
    $("at").addEventListener("input", () => { stop(); show(Number($("at").value)); });
    const resizing = new ResizeObserver(place);
    resizing.observe($("view").parentElement);
    place();
    choose(0);
    $("state").textContent = "Drag to turn, scroll or pinch to zoom";
}
