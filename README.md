# hypr-edgehover
## hover on the window, with mouse outside
`hypr-edgehover` is a Hyprland plugin for edge hover forwarding. When the pointer is in an outer monitor gap, on the physical edge over a layer-surface bar, or on a thin overhanging window strip, the plugin keeps the real cursor position unchanged but delivers pointer enter/motion to the adjacent target window as if the pointer were clamped just inside that window edge. Button, axis, and keyboard focus forwarding are configurable per scenario.

The plugin uses Hyprland's cancellable `input.mouse.move` event bus listener. It does not install function hooks and it does not call `refocus(overridePos)`.

## demo


https://github.com/user-attachments/assets/40aa2ccf-4c51-4f4d-948a-f94ff19ae562


## Configuration

`main` targets the latest official Hyprland release (v0.57.2); `hyprland-master` targets Hyprland's development `main`. Lua configuration only. All options live under `plugin:hypr_edgehover:`.

```lua
hl.config({
    plugin = {
        hypr_edgehover = {
            enabled = 1,
            edges = "lrtb",
            inset = 1,
            max_distance = 0,
            keyboard_focus = -1,
            gap_pass = "hover,click,scroll,keyboard",
            layer_pass = "hover,keyboard",
            layer_namespaces = "",
            layer_namespaces_exclude = "",
            overhang_pass = "hover,keyboard",
            overhang_threshold = 8,
            overhang_edge_width = 0,
            steal_edge_width = 2,
            zones_top = "0-100",
            zones_bottom = "0-100",
            zones_left = "0-100",
            zones_right = "0-100",
        },
    },
})
```

- `enabled` (`int`, default `1`): enable the motion interception.
- `edges` (`str`, default `"lrtb"`): enabled monitor edges. Use any combination of `l`, `r`, `t`, `b`.
- `inset` (`int`, default `1`): virtual pointer position in pixels inside the target window.
- `max_distance` (`int`, default `0`): maximum distance from the monitor edge that may trigger GAP forwarding. `0` means the full outer gap band.
- `keyboard_focus` (`int`, default `-1`): `-1` follows `input:follow_mouse == 1`, `0` never changes keyboard focus, `1` always follows the edge-hover target.
- `gap_pass` (`str`, default `"hover,click,scroll,keyboard"`): forwarded event classes for pure outer-gap forwarding.
- `layer_pass` (`str`, default `"hover,keyboard"`): forwarded event classes when the stock hit is a layer surface such as a bar.
- `layer_namespaces` (`str`, default empty): comma-separated layer-surface namespace allow-list for the LAYER scenario. Empty means all namespaces.
- `layer_namespaces_exclude` (`str`, default empty): comma-separated layer-surface namespace exclusion list. Both lists trim names and match exactly, case-sensitively. Exclusion wins over the allow-list. Use this to keep an auto-hidden dock's edge strip receiving pointer enter instead of forwarding to the adjacent window.
- `overhang_pass` (`str`, default `"hover,keyboard"`): forwarded event classes when the stock hit is a thin overhanging window strip.
- `overhang_threshold` (`int`, default `8`): visible goal thickness in pixels at or below which a window is considered an overhang. Thin windows are skipped as forwarding targets and do not block target selection behind them.
- `overhang_edge_width` (`int`, default `0`): optional physical-edge limit for OVERHANG forwarding. `0` engages over the whole exposed overhang strip; values greater than `0` additionally require the pointer to be within that many pixels of the enabled monitor edge.
- `steal_edge_width` (`int`, default `2`): monitor-edge strip width for LAYER forwarding, in logical pixels. Layer surfaces only engage when the pointer is within this distance of the enabled edge.
- `zones_top`, `zones_bottom`, `zones_left`, `zones_right` (`str`, default `"0-100"`): comma-separated percent ranges that enable forwarding on each edge. Horizontal edges run left to right; vertical edges run top to bottom. Invalid fragments are ignored, and an empty value matches nothing.

Pass-set values are comma-separated subsets of `hover`, `click`, `scroll`, and `keyboard`. If `hover` is absent, that scenario is disabled entirely. `keyboard` also respects `keyboard_focus`; setting `keyboard` in a pass set does not override the `keyboard_focus` policy.

Keyboard focus changes respect the target window's `no_follow_mouse` rule and only run when the focused window changes.

## Known Limitations

Hyprland skips its mouse-move path when the floored cursor coordinates are unchanged. If focus state changes while the cursor remains on the exact same floored edge-gap coordinate, edge-hover delivery may not refresh until the cursor moves to a different floored coordinate.

Bars do not receive hover feedback, tooltips, or hover styling inside active LAYER steal zones, because hover is being forwarded to the target window. Outside the `steal_edge_width` strip, the bar behaves normally.

Auto-hiding docks and bars that reveal themselves from a thin input strip at the screen edge do not open while a window can receive the forwarded motion. With the default `layer_namespaces = ""` and `steal_edge_width = 2`, that strip counts as a LAYER hit, so the dock never gets pointer enter. To keep such a dock working, add its namespace to `layer_namespaces_exclude`. `hyprctl layers` lists the namespaces.

With `input:off_window_axis_events = 2` or `3`, OVERHANG scroll forwarding can inherit Hyprland's stock off-window axis motion behavior and emit a motion event clamped relative to the thin overhanging window.

Windows whose visible goal edge thickness is less than or equal to `overhang_threshold` are treated as overhang strips and are never selected as edge-hover targets, including in the GAP scenario.

OVERHANG classification and target selection use Hyprland's goal geometry, so scrolling-layout animations do not repeatedly flip between thin-strip and normal-window behavior. Delivery is still clamped against the current surface geometry before pointer motion is sent.

Click forwarding is implemented without cancelling Hyprland's button events, so press/release pairing and mouse keybind handling stay on the stock path. A synthetic drag holds the exact surface that received the press until release or unmap.

Touch refocus uses Hyprland's stock hit testing. Windows with `confine_pointer` are excluded from synthetic targets. Equal geometry scores prefer the top window; if Hyprland reports a different window at the final virtual point, forwarding yields to stock input. Native input capture suspends synthetic forwarding and clears its pending state.

Plugin options remain available after `hyprctl reload full-reset`.

## Build

```sh
cmake -DCMAKE_BUILD_TYPE=Release -B build-cmake
cmake --build build-cmake -j$(nproc)
ctest --test-dir build-cmake --output-on-failure
```

The build requires `libeis-1.0` development headers for Hyprland's native input capture API. GCC and Clang are supported for compilation; match the compositor's compiler when building a loadable plugin.

The build uses the default `pkg-config hyprland` header tree. `HYPR_HEADER_ROOT`
is resolved inside that tree for `<src/...>` includes, so an unrelated system
Hyprland installation cannot satisfy them accidentally.

## hyprpm

```sh
hyprpm add https://github.com/gfhdhytghd/hypr-edgehover v0.1.1-v0.57.2
hyprpm enable hypr-edgehover
hyprpm update
```

On Hyprland's development `main`, select the plugin's development branch:

```sh
hyprpm add https://github.com/gfhdhytghd/hypr-edgehover origin/hyprland-master
hyprpm enable hypr-edgehover
hyprpm reload
```

The configured hyprpm output is `build-cmake/libhypr-edgehover.so`, matching the CMake target output.


### Viewflow remote input capture

When Viewflow's `viewflow-hyprland` plugin exports
`viewflow_input_capture_active_v1`, edgehover checks this optional synchronous
query before handling mouse motion, buttons, and wheel events. While capture
is active it clears its synthetic/sticky target and leaves physical events to
Viewflow, regardless of event-listener registration order. Local edge behavior
returns when capture ends. The query is resolved from the currently loaded
plugin handle on each call; no function pointer is retained across unload.
Viewflow is not a required dependency.

The local compatibility build used on this desktop is installed at
`~/.local/lib/hyprland/hypr-edgehover-viewflow.so`; `hypr-edgehover-local` loads
it after the existing startup `hyprpm reload` and before the config reload.
The root-owned hyprpm cache is unchanged. A manual `hyprpm reload` should be
followed by `hypr-edgehover-local` to keep using this local build.

## AI-powered maintenance

This repository uses AI-powered automated maintenance, shared with the maintainer's other
Hyprland plugins and the [Hyprland fork](https://github.com/gfhdhytghd/Hyprland). An agent
checks new issues, pull requests and comments every two hours (replies and reviews within
about ten minutes), so your [issues](https://github.com/gfhdhytghd/hypr-edgehover/issues)
and [pull requests](https://github.com/gfhdhytghd/hypr-edgehover/pulls) will usually be
handled or receive a response within three hours. Human maintainers periodically review the
project and its changes to ensure code quality.

The agent may reply, review, request changes, fix reproducible bugs, merge contributor pull
requests, and push to the long-lived branches (`main`, `hyprland-master`) and keep them in
sync. Before anything is merged or pushed, the change is built and tested in a sandbox
against the exact Hyprland revision each branch targets, loaded into a private headless
compositor, and reviewed independently. Larger changes (hooks or ABI, config semantics,
Hyprland pin bumps, packaging) are opened as a pull request for the maintainer instead.
Releases, tags and marketplace submissions stay manual.

If you want a human to look at something, say so in the issue or pull request; the agent
then steps back and briefs the maintainer. The pipeline is documented in
[hymission/maintenance](https://github.com/gfhdhytghd/hymission/tree/master/maintenance).

## License

Licensed under the GNU General Public License, version 3 only
(`GPL-3.0-only`). See [LICENSE](LICENSE).
