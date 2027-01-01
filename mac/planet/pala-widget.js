// Leseplanet vom Pala als Widget für die App Scriptable.
// Pala Sync setzt den Link ein und schreibt die Datei dahinter nach jedem Sync neu.
const LINK = "__LINK__"

const INK = Color.dynamic(new Color("#202020"), new Color("#eef3f0"))
const QUIET = Color.dynamic(new Color("#6b7472"), new Color("#9db0a7"))
const PAPER = Color.dynamic(Color.white(), new Color("#16201c"))
const TRACK = Color.dynamic(new Color("#ddebe4"), new Color("#2c3d35"))
const FILL = Color.dynamic(new Color("#499475"), new Color("#78b195"))

// The last state is kept for when there is no network
async function load() {
  const files = FileManager.local()
  const kept = files.joinPath(files.documentsDirectory(), "leseplanet.json")
  let problem = "Keine Verbindung zu pCloud"
  try {
    const request = new Request(LINK + (LINK.includes("?") ? "&" : "?") + "t=" + Date.now())
    request.timeoutInterval = 15
    const text = await request.loadString()
    problem = "Hinter dem Link liegt kein Planet. In Pala Sync „Aufs iPhone“ öffnen und den Link prüfen."
    const state = JSON.parse(text)
    if (!state.picture) throw new Error("kein Planet")
    files.writeString(kept, text)
    return state
  } catch (error) {
    return files.fileExists(kept) ? JSON.parse(files.readString(kept)) : { problem }
  }
}

function addPlanet(parent, state, side) {
  const image = parent.addImage(Image.fromData(Data.fromBase64String(state.picture)))
  image.imageSize = new Size(side, side)
  image.centerAlignImage()
}

function addBook(parent, book, width) {
  const title = parent.addText(book.title)
  title.font = Font.semiboldRoundedSystemFont(13)
  title.textColor = INK
  title.lineLimit = 1
  parent.addSpacer(3)
  const row = parent.addStack()
  row.centerAlignContent()
  const track = row.addStack()
  track.size = new Size(width, 5)
  track.cornerRadius = 2.5
  track.backgroundColor = TRACK
  const fill = track.addStack()
  fill.size = new Size(Math.max(5, width * book.percent / 100), 5)
  fill.cornerRadius = 2.5
  fill.backgroundColor = FILL
  track.addSpacer()
  row.addSpacer(7)
  const percent = row.addText(`${book.percent} %`)
  percent.font = Font.mediumRoundedSystemFont(11)
  percent.textColor = QUIET
  percent.lineLimit = 1
}

function build(state, family) {
  const widget = new ListWidget()
  widget.backgroundColor = PAPER
  widget.refreshAfterDate = new Date(Date.now() + 30 * 60 * 1000)
  widget.setPadding(8, 8, 8, 8)
  if (state.problem) {
    const text = widget.addText(state.problem)
    text.font = Font.mediumRoundedSystemFont(13)
    text.textColor = QUIET
    text.centerAlignText()
    return widget
  }
  // Widgets are about this much of the screen's width on every iPhone
  const screen = Math.min(Device.screenSize().width, Device.screenSize().height, 430)
  const width = screen * 0.85, small = screen * 0.36
  const books = state.books || []
  if (family === "small" || !books.length) {
    const box = widget.addStack()
    box.addSpacer()
    addPlanet(box, state, family === "large" ? width * 0.85 : small)
    box.addSpacer()
  } else if (family === "large") {
    const box = widget.addStack()
    box.addSpacer()
    addPlanet(box, state, width * 0.54)
    box.addSpacer()
    widget.addSpacer(12)
    const list = widget.addStack()
    list.layoutVertically()
    list.setPadding(0, 14, 0, 14)
    books.slice(0, 3).forEach((book, i) => {
      if (i) list.addSpacer(10)
      addBook(list, book, width - 92)
    })
  } else {
    const row = widget.addStack()
    row.centerAlignContent()
    addPlanet(row, state, small)
    row.addSpacer(14)
    const list = row.addStack()
    list.layoutVertically()
    books.slice(0, 3).forEach((book, i) => {
      if (i) list.addSpacer(books.length > 2 ? 7 : 12)
      addBook(list, book, width - small - 78)
    })
    row.addSpacer()
  }
  return widget
}

const widget = build(await load(), config.widgetFamily || "medium")
if (config.runsInWidget) Script.setWidget(widget)
else await widget.presentMedium()
Script.complete()
