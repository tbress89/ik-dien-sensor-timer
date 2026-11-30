# Stickers

A sticker for each box with a QR code that joins the box's Wi-Fi. Point the phone camera at
it, tap *Join*, and the timer opens by itself.

## Printing

- **Ready to print:** [`stickers.pdf`](stickers.pdf): an A4 sheet with two stickers per box
  (one spare), for the default password `goal12345`.
- **Print at 100 %** (turn off "fit to page"), so each sticker is 72 × 104 mm.
- Cut along the dashed lines. Use sticker paper, or normal paper with double-sided tape.
- **Outdoors:** cover it with wide clear tape or laminate it, so rain doesn't smudge it.
- Stick it on the lid or the back of the box, not on the front: the front faces the players.

## Changed a password or added a box?

Open [`stickers.html`](stickers.html) in Chrome or Safari on the Mac (with internet: the QR
codes are drawn by a small library from cdnjs). Change the Wi-Fi name or password at the
top. The stickers update as you type. Click **Print**.

To add a third box, add a line to `BOXES` in `stickers.html`.

To make a new `stickers.pdf` from the command line:

```bash
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --virtual-time-budget=5000 --no-pdf-header-footer --print-to-pdf=stickers.pdf stickers.html
```
