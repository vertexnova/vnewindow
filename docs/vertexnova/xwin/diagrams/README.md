# Diagrams

Draw.io sources for `vne::xwin`. The Markdown pages show the exported SVG files.

The band colors match the vnerhi and vnegfx architecture diagrams (consumers blue, entry and backends orange, host teal,
surfaces green, support indigo, events and native APIs purple).

## Files

| Source | Export | Shown in | Contents |
|--------|--------|----------|----------|
| context.drawio | context.svg | xwin.md, Figure 1 | Application, xwin, backends, vneevents |
| components.drawio | components.svg | xwin.md, Figure 2 | Manager, window, shared rules, backend interfaces, window system |
| event_loop.drawio | event_loop.svg | xwin.md, Figure 5 | `processEvents()`, `EventManager`, frame, `Input::nextFrame()` |
| architecture.drawio | architecture.svg | - | Layers from the application down to the native APIs |
| class_diagram.drawio | class_diagram.svg | xwin.md, Figure 3 | Public classes, `WindowRegistry`, `WindowController`, `EventEmitter`, value types |
| backend_classes.drawio | backend_classes.svg | xwin.md, Figure 4 | The eight backend pairs and the Objective-C helpers |

## Export to SVG

With [draw.io Desktop](https://github.com/jgraph/drawio-desktop/releases), from this directory:

```bash
drawio -x -f svg -o architecture.svg architecture.drawio
drawio -x -f svg -o class_diagram.svg class_diagram.drawio
drawio -x -f svg -o backend_classes.svg backend_classes.drawio
```

Or open the source in [app.diagrams.net](https://app.diagrams.net) and use File > Export as > SVG. Export a source
again whenever you change it.
