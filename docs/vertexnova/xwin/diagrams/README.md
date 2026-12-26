# Diagrams

Draw.io source for `vne::xwin`. Markdown on GitHub uses the exported SVG files.

Band colors match vnerhi / vnegfx architecture diagrams (consumers blue, entry/backends orange, host teal, surfaces green, support indigo, events/native purple).

## Export to SVG

If [draw.io Desktop](https://github.com/jgraph/drawio-desktop/releases) is installed:

```bash
drawio -x -f svg -o context.svg context.drawio
drawio -x -f svg -o architecture.svg architecture.drawio
drawio -x -f svg -o class_diagram.svg class_diagram.drawio
drawio -x -f svg -o backend_classes.svg backend_classes.drawio
drawio -x -f svg -o event_loop.svg event_loop.drawio
```

Or export every diagram in this folder:

```bash
drawio -x -f svg -o . .
```

Web: open [app.diagrams.net](https://app.diagrams.net), File -> Open from -> Device, File -> Export as -> SVG.

## Files

| Source | Output | Used in | Contents |
|--------|--------|---------|----------|
| context.drawio | context.svg | xwin.md overview | Application, xwin, backends, vneevents |
| architecture.drawio | architecture.svg | xwin.md | Layered bands (no arrows) |
| class_diagram.drawio | class_diagram.svg | not used (1.x API) | UML class diagram: interfaces, emitter, value types, enumerations |
| backend_classes.drawio | backend_classes.svg | not used (1.x API) | All 8 backend pairs, ObjC helpers, class flow only (no members) |
| event_loop.drawio | event_loop.svg | xwin.md event bridge | processEvents -> EventManager -> frame -> Input::nextFrame |

## Out of date

`class_diagram` and `backend_classes` describe the 1.x API (`IWindow`, one manager class per
backend) and are no longer shown in `xwin.md`, which has a current Mermaid overview instead. Redraw
or delete them.
