// Browsers do not let a page take a picture of itself. So this draws what the page shows once more, on a canvas. It knows
// only what this viewer uses: boxes with a background, texts, pictures, videos and the 3D view.

const kLongestSide = 1600; // Pixels. The author can read everything, and the file stays small.
const kBehindModel = "#e9eff5"; // The middle of the gradient behind the 3D view

/// Gives a canvas with the visible part of the page. The 3D view must have been drawn in the same moment, because a
/// browser forgets its picture afterwards.
export function pictureOfScreen() {
    const share = Math.min(devicePixelRatio, kLongestSide / Math.max(innerWidth, innerHeight));
    const canvas = document.createElement("canvas");
    canvas.width = Math.round(innerWidth * share);
    canvas.height = Math.round(innerHeight * share);
    const pen = canvas.getContext("2d");
    pen.scale(share, share);
    pen.fillStyle = getComputedStyle(document.body).backgroundColor;
    pen.fillRect(0, 0, innerWidth, innerHeight);
    paint(document.body, pen); // An open dialog is its last visible child, and so on top.
    return canvas;
}

function paint(element, pen) {
    const style = getComputedStyle(element);
    if (style.display === "none" || style.visibility === "hidden") {
        return;
    }
    const box = element.getBoundingClientRect();
    pen.save();
    pen.globalAlpha *= Number(style.opacity);
    paintBox(box, style, pen);
    if (style.overflowY !== "visible") {
        pen.beginPath();
        pen.rect(box.x, box.y, box.width, box.height);
        pen.clip();
    }
    if (element instanceof HTMLImageElement) {
        paintPicture(element, element.naturalWidth, element.naturalHeight, box, pen);
    } else if (element instanceof HTMLVideoElement) {
        paintPicture(element, element.videoWidth, element.videoHeight, box, pen);
    } else if (element instanceof HTMLCanvasElement) {
        pen.fillStyle = kBehindModel;
        pen.fillRect(box.x, box.y, box.width, box.height);
        paintPicture(element, element.width, element.height, box, pen);
    } else if (element instanceof HTMLInputElement) {
        paintTyped(element, style, box, pen);
    }
    for (const child of element.childNodes) {
        if (child instanceof Element) {
            paint(child, pen);
        } else if (child instanceof Text) {
            paintText(child, style, pen);
        }
    }
    pen.restore();
}

function paintBox(box, style, pen) {
    const line = parseFloat(style.borderTopWidth);
    pen.beginPath();
    pen.roundRect(box.x + line / 2, box.y + line / 2, Math.max(0, box.width - line), Math.max(0, box.height - line), parseFloat(style.borderTopLeftRadius) || 0);
    pen.fillStyle = style.backgroundColor;
    pen.fill();
    if (line > 0) {
        pen.lineWidth = line;
        pen.strokeStyle = style.borderTopColor;
        pen.stroke();
    }
}

/// As large as its box allows, without changing its shape
function paintPicture(source, width, height, box, pen) {
    if (width > 0 && height > 0 && box.width > 0 && box.height > 0) {
        const share = Math.min(box.width / width, box.height / height);
        pen.drawImage(source, box.x + (box.width - width * share) / 2, box.y + (box.height - height * share) / 2, width * share, height * share);
    }
}

/// What someone typed into a field, which has one line
function paintTyped(field, style, box, pen) {
    pen.save();
    pen.beginPath();
    pen.rect(box.x, box.y, box.width, box.height);
    pen.clip();
    pen.font = `${style.fontStyle} ${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
    pen.fillStyle = style.color;
    pen.textBaseline = "middle";
    pen.fillText(field.value, box.x + parseFloat(style.borderLeftWidth) + parseFloat(style.paddingLeft), box.y + box.height / 2);
    pen.restore();
}

/// Word by word, where the browser has put them
function paintText(node, style, pen) {
    pen.font = `${style.fontStyle} ${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
    pen.fillStyle = style.color;
    const range = document.createRange();
    const draw = (from, to) => {
        range.setStart(node, from);
        range.setEnd(node, to);
        const places = range.getClientRects();
        const text = node.data.slice(from, to);
        if (places.length > 1 && text.length > 1) {
            for (let i = from; i < to; ++i) {
                draw(i, i + 1); // The word goes on in the next line.
            }
        } else if (places.length > 0) {
            const { fontBoundingBoxAscent: up, fontBoundingBoxDescent: down } = pen.measureText(text);
            pen.fillText(text, places[0].x, places[0].y + (places[0].height - up - down) / 2 + up);
        }
    };
    for (const word of node.data.matchAll(/\S+/g)) {
        draw(word.index, word.index + word[0].length);
    }
}
