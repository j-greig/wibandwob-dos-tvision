from __future__ import annotations

import asyncio
import logging
import os
import time
from typing import Any, Dict, Optional

from fastapi import FastAPI, HTTPException, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware

from .controller import Controller
from .events import EventHub
from .models import Rect, WindowType

# MCP Integration
try:
    from fastapi_mcp import FastApiMCP
    MCP_AVAILABLE = True
except ImportError:
    MCP_AVAILABLE = False

from .schemas import (
    AppStateModel, BatchLayoutRequest, BatchLayoutResponse, BatchPrimersRequest, BatchPrimersResponse,
    BrowserClipReq, BrowserCopyReq, BrowserFetchReq, BrowserFetchRequest, BrowserFindReq, BrowserGetContentReq,
    BrowserOpenReq, BrowserRenderReq, BrowserSetModeReq, CanvasInfo, Capabilities, DesktopInfo,
    GalleryArrangeRequest, GalleryArrangeResponse, GalleryArrangement, MenuCommand, MonodrawLoadRequest,
    MonodrawParseRequest, PaintCellRequest, PaintClearRequest, PaintLineRequest, PaintRectRequest, PatternMode,
    PrimerInfo, PrimerMetadata, PrimersListResponse, RectModel, RenderBundle, ScreenshotReq, SendFigletReq,
    SendMultiFigletReq, SendTextReq, StateExportReq, StateImportReq, ThemeMode, ThemeVariant, WindowCreate,
    WindowMoveResize, WindowPropsUpdate, WindowState, WorkspaceOpen, WorkspaceSave,
)
from .browser import BrowserSession, fetch_and_convert


from .gallery import (SHADOW_W, SHADOW_H, CANVAS_BOTTOM_EXTRA, _get_primer_metadata, build_algo_map,
                      find_primer, primer_files)


def _window_state(w) -> WindowState:
    """A controller window as the API answers it. A type the Python enum does not know is a plain string."""
    return WindowState(
        id=w.id,
        type=getattr(w.type, "value", w.type),
        title=w.title,
        rect=RectModel(x=w.rect.x, y=w.rect.y, w=w.rect.w, h=w.rect.h),
        z=w.z,
        focused=w.focused,
        zoomed=w.zoomed,
        props=w.props,
    )


def _checked(res: Dict[str, Any], error: str, status: int = 400) -> Dict[str, Any]:
    """The controller's answer, or its error (`error` when it names none) as an HTTP status."""
    if not res.get("ok"):
        raise HTTPException(status_code=status, detail=res.get("error", error))
    return res


def _not_err(resp: Any) -> Any:
    """An IPC reply, or its `err ...` as a 422."""
    if isinstance(resp, str) and resp.lower().startswith("err"):
        raise HTTPException(status_code=422, detail=resp)
    return resp


async def _window_or_404(call) -> WindowState:
    try:
        return _window_state(await call)
    except KeyError:
        raise HTTPException(status_code=404, detail="window not found")


def _primer_info(path: str) -> Dict[str, Any]:
    meta = _get_primer_metadata(path)
    return {"width": meta["width"], "height": meta["height"], "aspect_ratio": meta["aspect_ratio"],
            "size_kb": round(os.path.getsize(path) / 1024, 1)}


def _overlaps(rects) -> int:
    """How many pairs of (x, y, w, h) share a cell."""
    return sum(ax < bx + bw and ax + aw > bx and ay < by + bh and ay + ah > by
               for i, (ax, ay, aw, ah) in enumerate(rects) for bx, by, bw, bh in rects[i + 1:])


def _primer_key(name: str) -> str:
    return os.path.basename(name).replace(".txt", "").lower()


def make_app() -> FastAPI:
    app = FastAPI(title="Test Pattern Control API", version="v1")

    app.add_middleware(
        CORSMiddleware,
        allow_origins=["http://localhost", "http://127.0.0.1", "*"],
        allow_credentials=True,
        allow_methods=["*"],
        allow_headers=["*"],
    )

    events = EventHub()
    ctl = Controller(events)
    from .show import register as register_show, TypeReq, GlideReq
    register_show(app, events)
    show = app.state.show
    from .show_stage import register as register_stage
    register_stage(app)
    from .show_ops import register as register_ops
    register_ops(app, ctl)
    from .tr808 import register as register_tr808
    register_tr808(app, app.state.show_bus)
    from .board import register as register_board
    register_board(app)

    # ----- Routes -----
    @app.get("/health")
    async def health() -> Dict[str, Any]:
        return {"ok": True}

    @app.get("/capabilities", response_model=Capabilities)
    async def capabilities() -> Capabilities:
        caps = await ctl.get_capabilities()
        return Capabilities(
            version=str(caps.get("version", "v1")),
            window_types=list(caps.get("window_types", [t.value for t in WindowType])),
            commands=list(caps.get("commands", [])),
            properties=dict(caps.get("properties", {})),
        )

    @app.get("/commands",
             summary="List all available commands with descriptions and parameter hints",
             description="Returns the full command registry from the C++ TUI app. "
                         "Each command has a name, description, and whether it requires parameters. "
                         "Use POST /menu/command to execute any command by name.")
    async def list_commands() -> Dict[str, Any]:
        """Agent-friendly command discovery endpoint.

        Returns the full command manifest so agents can discover what
        actions are available without hardcoding command names."""
        registry = await ctl.get_registry_capabilities()
        commands = registry.get("commands", [])
        return {
            "count": len(commands),
            "commands": commands,
            "execute_via": "POST /menu/command {command: '<name>', args: {key: value}}",
        }

    @app.get("/state", response_model=AppStateModel)
    async def state() -> AppStateModel:
        st = await ctl.get_state()
        return AppStateModel(
            pattern_mode=st.pattern_mode,
            theme_mode=st.theme_mode,
            theme_variant=st.theme_variant,
            windows=[_window_state(w) for w in st.windows],
            canvas=CanvasInfo(
                width=st.canvas_width,
                height=st.canvas_height,
                cols=st.canvas_width,
                rows=st.canvas_height
            ),
            desktop=DesktopInfo(
                w=st.desktop_w,
                h=st.desktop_h,
                cell_aspect=st.cell_aspect,
            ),
            last_workspace=st.last_workspace,
            last_screenshot=st.last_screenshot,
            uptime_sec=time.time() - st.started_at,
        )

    @app.post("/windows", response_model=WindowState)
    async def create_window(payload: WindowCreate) -> WindowState:
        try:
            wtype = WindowType(payload.type)
        except ValueError:
            raise HTTPException(status_code=400, detail="unknown window type")
        rect = Rect(**payload.rect.model_dump()) if payload.rect else None
        return _window_state(await ctl.create_window(wtype, title=payload.title, rect=rect, props=payload.props))

    @app.post("/windows/{win_id}/move", response_model=WindowState)
    async def move(win_id: str, payload: WindowMoveResize) -> WindowState:
        if payload.ms:  # glide: travel there over ms instead of jumping
            if payload.x is None or payload.y is None:
                raise HTTPException(status_code=400, detail="glide needs x and y")
            await show.glide(win_id, GlideReq(x=payload.x, y=payload.y, w=payload.w, h=payload.h,
                                              ms=payload.ms, ease=payload.ease or "inout", actor=payload.actor))
        return await _window_or_404(ctl.move_resize(win_id, x=payload.x, y=payload.y, w=payload.w, h=payload.h))

    @app.post("/windows/{win_id}/focus", response_model=WindowState)
    async def focus(win_id: str) -> WindowState:
        return await _window_or_404(ctl.focus(win_id))

    @app.post("/windows/{win_id}/clone", response_model=WindowState)
    async def clone(win_id: str) -> WindowState:
        return await _window_or_404(ctl.clone(win_id))

    @app.post("/windows/{win_id}/close")
    async def close(win_id: str) -> Dict[str, Any]:
        await ctl.close(win_id)
        return {"ok": True}

    @app.post("/windows/{win_id}/send_text")
    async def send_text(win_id: str, payload: SendTextReq) -> Dict[str, Any]:
        if payload.cps:  # typed reveal: key by key at cps characters a second
            return await show.type_text(win_id, TypeReq(content=payload.content, cps=payload.cps,
                                                        mode=payload.mode, position=payload.position,
                                                        actor=payload.actor))
        return _checked(await ctl.send_text(win_id, payload.content, payload.mode, payload.position), "ipc_send_text_failed", 502)

    @app.post("/text_editor/send_text")
    async def send_text_auto(payload: SendTextReq) -> Dict[str, Any]:
        """Send text to any text editor window, creating one if none exists"""
        return _checked(await ctl.send_text("auto", payload.content, payload.mode, payload.position), "ipc_send_text_failed", 502)

    @app.post("/windows/{win_id}/send_figlet")
    async def send_figlet(win_id: str, payload: SendFigletReq) -> Dict[str, Any]:
        return _checked(await ctl.send_figlet(win_id, payload.text, payload.font, payload.width or 0, payload.mode), "ipc_send_figlet_failed", 502)

    @app.post("/text_editor/send_figlet")
    async def send_figlet_auto(payload: SendFigletReq) -> Dict[str, Any]:
        """Send figlet ASCII art to any text editor window, creating one if none exists"""
        return _checked(await ctl.send_figlet("auto", payload.text, payload.font, payload.width or 0, payload.mode), "ipc_send_figlet_failed", 502)

    @app.post("/windows/{win_id}/send_multi_figlet")
    async def send_multi_figlet(win_id: str, payload: SendMultiFigletReq) -> Dict[str, Any]:
        """Send multiple figlet segments with different fonts"""
        # For now, concatenate all segments - can be enhanced later for true multi-segment support
        combined_text = ""
        for segment in payload.segments:
            combined_text += f"[Font: {segment.font}] {segment.text}{payload.separator}"

        # Use the first font as default for the combined text
        first_font = payload.segments[0].font if payload.segments else "standard"
        return await ctl.send_figlet(win_id, combined_text, first_font, 0, payload.mode)

    @app.post("/windows/cascade")
    async def cascade() -> Dict[str, Any]:
        await ctl.cascade()
        return {"ok": True}

    @app.post("/windows/tile")
    async def tile(payload: Optional[Dict[str, Any]] = None) -> Dict[str, Any]:
        cols = (payload or {}).get("cols", 2)
        await ctl.tile(cols)
        return {"ok": True}

    @app.post("/windows/close_all", operation_id="canvas_clear",
              summary="Close all open windows and clear the canvas")
    async def close_all() -> Dict[str, Any]:
        await ctl.close_all()
        return {"ok": True}

    @app.post("/props/{win_id}")
    async def set_props(win_id: str, payload: WindowPropsUpdate) -> Dict[str, Any]:
        try:
            await ctl.set_props(win_id, payload.props)
        except KeyError:
            raise HTTPException(status_code=404, detail="window not found")
        except ValueError as exc:  # window_colour refused (unknown colour, ink out of range)
            raise HTTPException(status_code=400, detail=str(exc))
        return {"ok": True}

    @app.post("/menu/command")
    async def menu_command(payload: MenuCommand) -> Dict[str, Any]:
        res = await ctl.exec_command(payload.command, payload.args, actor=payload.actor or "api")
        if not res.get("ok"):
            logging.warning(f"[menu/command] {payload.command} failed: {res}")
            raise HTTPException(status_code=400, detail=res.get("error", "command_failed"))
        return res

    @app.post("/pattern_mode")
    async def pattern_mode(payload: PatternMode) -> Dict[str, Any]:
        await ctl.set_pattern_mode(payload.mode)
        return {"ok": True}

    @app.post("/theme/mode")
    async def theme_mode(payload: ThemeMode) -> Dict[str, Any]:
        return _checked(await ctl.set_theme_mode(payload.mode), "set_theme_mode_failed")

    @app.post("/theme/variant")
    async def theme_variant(payload: ThemeVariant) -> Dict[str, Any]:
        return _checked(await ctl.set_theme_variant(payload.variant, payload.sweep_ms), "set_theme_variant_failed")

    @app.post("/theme/reset")
    async def theme_reset() -> Dict[str, Any]:
        return _checked(await ctl.reset_theme(), "reset_theme_failed")

    @app.post("/workspace/save")
    async def workspace_save(payload: WorkspaceSave) -> Dict[str, Any]:
        return _checked(await ctl.save_workspace(payload.path), "workspace_save_failed")

    @app.post("/workspace/open")
    async def workspace_open(payload: WorkspaceOpen) -> Dict[str, Any]:
        return _checked(await ctl.open_workspace(payload.path), "workspace_open_failed")

    @app.post("/state/export")
    async def state_export(payload: StateExportReq) -> Dict[str, Any]:
        return _checked(await ctl.export_state(payload.path, payload.format), "export_failed")

    @app.post("/state/import")
    async def state_import(payload: StateImportReq) -> Dict[str, Any]:
        return _checked(await ctl.import_state(payload.path, payload.mode), "import_failed")

    @app.post("/paint/cell")
    async def paint_cell(payload: PaintCellRequest) -> Dict[str, Any]:
        _not_err(await ctl.paint("cell", payload.win_id, x=payload.x, y=payload.y, fg=payload.fg, bg=payload.bg))
        return {"ok": True}

    stroke = {"win_id", "x0", "y0", "x1", "y1", "erase"}

    @app.post("/paint/line")
    async def paint_line(payload: PaintLineRequest) -> Dict[str, Any]:
        _not_err(await ctl.paint("line", **payload.model_dump(include=stroke)))
        return {"ok": True}

    @app.post("/paint/rect")
    async def paint_rect(payload: PaintRectRequest) -> Dict[str, Any]:
        _not_err(await ctl.paint("rect", **payload.model_dump(include=stroke)))
        return {"ok": True}

    @app.post("/paint/clear")
    async def paint_clear(payload: PaintClearRequest) -> Dict[str, Any]:
        _not_err(await ctl.paint("clear", payload.win_id))
        return {"ok": True}

    @app.get("/paint/export/{win_id}")
    async def paint_export(win_id: str) -> Dict[str, Any]:
        return dict(_not_err(await ctl.paint_export(win_id)))

    # ── Generative Lab ──────────────────────────────────
    @app.post("/gen_lab/{win_id}")
    async def gen_lab_action(win_id: str, payload: Dict[str, Any] = {}) -> Dict[str, Any]:
        """Control a Generative Lab window.

        Actions:
          get_info         — return current state (preset, seed, speed, stamps, status)
          set_preset       — {name: "coral-reef"} or {index: 3}
          set_seed         — {seed: 42}
          new_seed         — random new seed, same preset
          mutate           — new seed (M key)
          pause            — pause generation
          resume           — resume generation
          toggle_pause     — toggle pause/resume (Space key)
          step             — advance one tick when paused (. key)
          save             — save current frame to exports/ (S key)
          set_speed        — {ms: 100} (10-500)
          set_max_ticks    — {ticks: 5000}
          stamp            — {path: "...", mode: "locked|seeded|canvas", position: "centre|random|custom", x: 0, y: 0}
          clear_stamps     — remove all stamps (X key)
          cycle_preset     — next preset (TAB key)
          list_primers     — return available primer files
        """
        action = payload.pop("action", None)
        if not action:
            raise HTTPException(status_code=400, detail="missing 'action' field")
        resp = await ctl.gen_lab_action(win_id, action, payload)
        if isinstance(resp, dict) and not resp.get("ok", True):
            raise HTTPException(status_code=422, detail=resp.get("error", "gen_lab action failed"))
        return resp

    @app.post("/browser/open")
    async def browser_open(payload: BrowserOpenReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_open(payload.url, payload.window_id, payload.mode), "browser_open_failed")

    def browser_verb(verb: str, act) -> None:
        async def route(window_id: str) -> Dict[str, Any]:
            return _checked(await act(window_id), f"browser_{verb}_failed")
        app.post(f"/browser/{{window_id}}/{verb}", name=f"browser_{verb}")(route)

    for verb, act in (("back", ctl.browser_back), ("forward", ctl.browser_forward), ("refresh", ctl.browser_refresh),
                      ("summarise", ctl.browser_summarise), ("gallery", ctl.browser_toggle_gallery)):
        browser_verb(verb, act)

    @app.post("/browser/{window_id}/find")
    async def browser_find(window_id: str, payload: BrowserFindReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_find(window_id, payload.query, payload.direction), "browser_find_failed")

    @app.post("/browser/{window_id}/set_mode")
    async def browser_set_mode(window_id: str, payload: BrowserSetModeReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_set_mode(window_id, payload.headings, payload.images), "browser_set_mode_failed")

    @app.post("/browser/fetch_ext")
    async def browser_fetch_ext(payload: BrowserFetchReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_fetch(
            payload.url,
            payload.reader,
            payload.format,
            payload.images or "none",
            payload.width or 80,
        ), "browser_fetch_failed")

    @app.post("/browser/render")
    async def browser_render(payload: BrowserRenderReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_render(payload.markdown, payload.headings or "plain", payload.images or "none", payload.width or 80), "browser_render_failed")

    @app.post("/browser/get_content")
    async def browser_get_content(payload: BrowserGetContentReq) -> Dict[str, Any]:
        return _checked(await ctl.browser_get_content(payload.window_id, payload.format), "browser_get_content_failed")

    @app.post("/browser/{window_id}/extract_links")
    async def browser_extract_links(window_id: str, payload: Optional[Dict[str, Any]] = None) -> Dict[str, Any]:
        pattern = (payload or {}).get("filter")
        return _checked(await ctl.browser_extract_links(window_id, pattern=pattern), "browser_extract_links_failed")

    @app.post("/browser/{window_id}/clip")
    async def browser_clip(window_id: str, payload: Optional[BrowserClipReq] = None) -> Dict[str, Any]:
        p = payload.path if payload else None
        include_images = payload.include_images if payload else False
        return _checked(await ctl.browser_clip(window_id, path=p, include_images=include_images), "browser_clip_failed")

    @app.post("/browser/{window_id}/copy")
    async def browser_copy(window_id: str, payload: Optional[BrowserCopyReq] = None) -> Dict[str, Any]:
        p = payload or BrowserCopyReq()
        return _checked(await ctl.browser_copy(
            window_id,
            fmt=p.format,
            include_image_urls=p.include_image_urls,
            image_url_mode=p.image_url_mode,
        ), "browser_copy_failed")

    @app.get("/terminal/{window_id}/output")
    async def terminal_output(window_id: str) -> Dict[str, Any]:
        """Read the visible text content of a terminal window.

        Use 'active' as window_id to target the first open terminal.
        """
        params: Dict[str, Any] = {}
        if window_id and window_id != "active":
            params["window_id"] = window_id
        res = await ctl.exec_command("terminal_read", params, actor="api")
        if not res.get("ok"):
            raise HTTPException(status_code=404, detail=res.get("error", "no terminal window"))
        text = res.get("result", "").replace("\x00", "")
        return {"window_id": window_id, "text": text}

    @app.post("/screenshot")
    async def screenshot(payload: Optional[ScreenshotReq] = None) -> Dict[str, Any]:
        return _checked(await ctl.screenshot((payload or ScreenshotReq()).path), "screenshot_failed")

    @app.post("/windows/batch_layout", response_model=BatchLayoutResponse)
    async def windows_batch_layout(payload: BatchLayoutRequest) -> BatchLayoutResponse:
        return await ctl.batch_layout(payload)

    @app.post("/primers/batch", response_model=BatchPrimersResponse)
    async def batch_primers(payload: BatchPrimersRequest) -> BatchPrimersResponse:
        """Spawn up to 20 primer windows at specified positions"""
        windows = []
        skipped = []

        for primer_spec in payload.primers:
            try:
                # Create text_view window with primer path
                # Let text_view auto-size by only specifying position, not dimensions
                win = await ctl.create_window(
                    WindowType.text_view,
                    title=primer_spec.title or primer_spec.primer_path.split('/')[-1].replace('.txt', ''),
                    rect=Rect(x=primer_spec.x, y=primer_spec.y, w=-1, h=-1),  # -1 = auto-size
                    props={"path": primer_spec.primer_path}
                )
                windows.append(_window_state(win))
            except Exception as e:
                skipped.append(f"{primer_spec.primer_path}: {str(e)}")

        return BatchPrimersResponse(windows=windows, skipped=skipped)

    @app.get("/primers/list", response_model=PrimersListResponse)
    async def list_primers() -> PrimersListResponse:
        """List all available primer files across module directories"""
        primers = []
        for path in primer_files():
            try:
                name = os.path.basename(path)
                primers.append(PrimerInfo(name=name.replace(".txt", ""), path=path, **_primer_info(path)))
            except Exception:
                continue
        return PrimersListResponse(primers=primers, count=len(primers))

    @app.get("/primers/{filename}/metadata", response_model=PrimerMetadata,
             summary="Get intrinsic dimensions of a single primer file",
             description="Returns width (max line length), height (line count of first frame), "
                         "and aspect_ratio. Cached after first read. Filename is the basename, e.g. 'foo.txt'.")
    async def primer_metadata(filename: str) -> PrimerMetadata:
        """Dimension lookup for a single primer — foundation for smart_gallery_arrange."""
        path = find_primer(filename)
        if not path:
            raise HTTPException(status_code=404, detail=f"primer not found: {filename}")
        meta = _get_primer_metadata(path)
        return PrimerMetadata(filename=filename, line_count=meta["line_count"],
                              max_line_width=meta["max_line_width"], **_primer_info(path))

    @app.post("/gallery/arrange", response_model=GalleryArrangeResponse,
              operation_id="gallery_arrange",
              summary="Arrange primers on the canvas using a layout algorithm",
              description=(
                  "Opens primer files and positions them on the TUI canvas using one of 8 layout algorithms. "
                  "Set frameless=true + shadowless=true for a pure art-installation look (no border, no shadow). "
                  "Algorithms: masonry | fit_rows | masonry_horizontal | packery | cells_by_row | poetry | "
                  "cluster (rectpack MaxRects, organic, use for gallery walls) | "
                  "stamp (repeat one primer as text/grid/wave/spiral/cross/border/diagonal pattern). "
                  "Pass preview=true to get placement plan without opening windows. "
                  "Use options={} for per-algorithm params — see options field description for full reference."
              ))
    async def gallery_arrange(payload: GalleryArrangeRequest) -> GalleryArrangeResponse:
        """Smart gallery arrangement — E012 core feature.

        1. Resolve each filename to a full path and measure its dimensions.
        2. Run the requested layout algorithm.
        3. Apply via tui_move_window (unless preview=true).
        4. Return the arrangement plan + utilisation stats.
        """
        # 1. Resolve canvas dimensions
        canvas_w = payload.canvas_width
        canvas_h = payload.canvas_height
        if canvas_w == 0 or canvas_h == 0:
            state = await ctl.get_state()
            canvas_w = canvas_w or state.canvas_width or 320
            canvas_h = canvas_h or state.canvas_height or 78

        # 2. Gather metadata for each requested filename. Missing primers are skipped (the caller can compare counts).
        found = {name: find_primer(name) for name in payload.filenames}
        primers_meta = [{"filename": name, "path": found[name],
                         "width": _get_primer_metadata(found[name])["width"] or 80,
                         "height": _get_primer_metadata(found[name])["height"] or 24}
                        for name in payload.filenames if found[name]]

        # 3. Run layout algorithm
        algo = payload.algorithm.lower()
        algo_map = build_algo_map(primers_meta, canvas_w, canvas_h, payload.padding, payload.margin,
                                  payload.options or {})
        if algo not in algo_map:
            algo = "masonry"

        # 4. Build arrangement objects + compute stats
        arrangement = [GalleryArrangement(**p) for p in algo_map[algo]()]
        canvas_area = canvas_w * canvas_h
        utilization = round(sum(a.width * a.height for a in arrangement) / canvas_area, 3) if canvas_area > 0 else 0.0
        overlaps = _overlaps([(a.x, a.y, a.width, a.height) for a in arrangement])

        # Bounds check — window + shadow must stay within canvas
        out_of_bounds = 0
        for a in arrangement:
            if (a.x < 0 or a.y < 0
                    or a.x + a.width  + SHADOW_W > canvas_w
                    or a.y + a.height + SHADOW_H + CANVAS_BOTTOM_EXTRA > canvas_h):
                out_of_bounds += 1
                logging.warning(
                    "OOB %s: x=%d y=%d w=%d h=%d shadow_right=%d shadow_bottom=%d canvas=%dx%d",
                    a.filename, a.x, a.y, a.width, a.height,
                    a.x + a.width + SHADOW_W, a.y + a.height + SHADOW_H + CANVAS_BOTTOM_EXTRA,
                    canvas_w, canvas_h,
                )

        # 5. Apply (unless preview)
        applied = False
        if not payload.preview:
            # open-fresh when: duplicates in this call, OR caller explicitly wants fresh windows
            all_fnames = [a.filename for a in arrangement]
            has_dupes  = payload.force_open or len(all_fnames) != len(set(all_fnames))

            # Open windows by primer name, then by title (unique-filename mode only)
            win_map: dict[str, str] = {}
            if not has_dupes:
                for w in (await ctl.get_state()).windows:
                    if w.props and "path" in w.props:
                        win_map[_primer_key(w.props["path"])] = w.id
                    title_key = (w.title or "").lower().replace(".txt", "").split(" - ")[0].strip()
                    if title_key and w.id not in win_map.values():
                        win_map[title_key] = w.id

            # A window placed once is not used again, so duplicates each get their own
            used_ids: set[str] = set()

            async def open_fresh(place) -> Optional[str]:
                open_args: dict = {"path": found[place.filename], "x": place.x, "y": place.y,
                                   "w": place.width, "h": place.height}
                if payload.frameless:
                    open_args["frameless"] = "true"
                if payload.shadowless:
                    open_args["shadowless"] = "true"
                if payload.show_title:
                    open_args["title"] = place.filename.removesuffix(".txt")
                res = await ctl.exec_command("open_primer", open_args, actor="gallery_arrange")
                if not res.get("ok"):
                    return None
                return next((w.id for w in (await ctl.get_state()).windows
                             if w.props and "path" in w.props and w.id not in used_ids
                             and _primer_key(w.props["path"]) == _primer_key(place.filename)), None)

            for place in arrangement:
                win_id = win_map.get(place.filename.replace(".txt", "").lower())
                if not win_id or win_id in used_ids:
                    win_id = place.window_id = await open_fresh(place)
                if win_id:
                    try:
                        await ctl.move_resize(win_id, x=place.x, y=place.y, w=place.width, h=place.height)
                        place.window_id = win_id
                        used_ids.add(win_id)
                    except Exception:
                        pass
            applied = True

        return GalleryArrangeResponse(
            ok=True,
            algorithm=algo,
            arrangement=arrangement,
            canvas_width=canvas_w,
            canvas_height=canvas_h,
            canvas_utilization=utilization,
            overlaps=overlaps,
            out_of_bounds=out_of_bounds,
            applied=applied,
            preview=payload.preview,
        )

    @app.post("/gallery/clear", operation_id="gallery_clear",
              summary="Close all windows and clear the canvas",
              description="Alias for /windows/close_all in the gallery namespace. "
                          "Always call this before a new gallery/arrange run.")
    async def gallery_clear() -> Dict[str, Any]:
        await ctl.close_all()
        return {"ok": True}

    @app.post("/timeline/cancel")
    async def timeline_cancel(body: Dict[str, Any]) -> Dict[str, Any]:
        gid = str((body or {}).get("timeline_id") or (body or {}).get("group_id") or "")
        if not gid:
            raise HTTPException(status_code=400, detail="missing timeline_id (or group_id)")
        rec = app.state.director.cancel(gid)   # POST /show/timeline ids
        if rec is not None:
            return {"ok": True, "timeline_id": gid, "canceled": 1, **rec}
        return await ctl.cancel_timeline(gid)

    @app.get("/timeline/status")
    async def timeline_status(group_id: str) -> Dict[str, Any]:
        rec = app.state.director.timelines.get(group_id)
        if rec is not None:
            return {k: v for k, v in rec.items() if not k.startswith("_")}
        return await ctl.get_timeline_status(group_id)

    # ----- Monodraw Integration -----

    @app.post("/monodraw/load")
    async def monodraw_load(payload: MonodrawLoadRequest) -> Dict[str, Any]:
        """Load Monodraw JSON file and spawn windows OR import to text editor."""
        return await ctl.load_monodraw_file(
            file_path=payload.file_path,
            scale=payload.scale,
            offset_x=payload.offset_x,
            offset_y=payload.offset_y,
            window_types=payload.window_types,
            target=payload.target,
            layers_filter=payload.layers,
            mode=payload.mode,
            flatten=payload.flatten,
            insert_position=payload.insert_position,
            insert_header=payload.insert_header
        )

    @app.post("/monodraw/parse")
    async def monodraw_parse(payload: MonodrawParseRequest) -> Dict[str, Any]:
        """Parse Monodraw file without creating windows (preview mode)."""
        return await ctl.parse_monodraw_file(payload.file_path)

    # ----- Browser -----

    browser_session = BrowserSession()

    @app.post("/browser/fetch", response_model=RenderBundle)
    async def browser_fetch(payload: BrowserFetchRequest) -> RenderBundle:
        """Fetch a URL, extract readable content, return RenderBundle."""
        try:
            bundle = await asyncio.to_thread(fetch_and_convert, payload.url)
        except Exception as e:
            raise HTTPException(status_code=502, detail=str(e))
        browser_session.navigate(bundle)
        return RenderBundle(**bundle)

    @app.post("/browser/back", response_model=RenderBundle)
    async def browser_back() -> RenderBundle:
        """Navigate back in browser session history."""
        bundle = browser_session.back()
        if bundle is None:
            raise HTTPException(status_code=404, detail="no previous page in history")
        return RenderBundle(**bundle)

    @app.post("/browser/forward", response_model=RenderBundle)
    async def browser_forward() -> RenderBundle:
        """Navigate forward in browser session history."""
        bundle = browser_session.forward()
        if bundle is None:
            raise HTTPException(status_code=404, detail="no next page in history")
        return RenderBundle(**bundle)

    @app.websocket("/ws")
    async def ws(websocket: WebSocket) -> None:
        await websocket.accept()
        await events.add(websocket)
        try:
            while True:
                # Keep connection alive; ignore client messages for now
                await websocket.receive_text()
        except WebSocketDisconnect:
            await events.remove(websocket)

    # MCP Integration
    if MCP_AVAILABLE:
        mcp = FastApiMCP(app)
        mcp.mount_http()  # Mounts MCP server at /mcp with HTTP transport
        print("✅ MCP server mounted at /mcp")
        print(f"🔗 MCP URL: http://127.0.0.1:{os.environ.get('WIBWOB_API_PORT', '8089')}/mcp")
    else:
        print("⚠️  MCP not available - install 'fastapi-mcp' for MCP support")

    return app


app = make_app()


if __name__ == "__main__":
    import argparse
    import uvicorn

    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=int(os.environ.get("WIBWOB_API_PORT", "8089")))
    uvicorn.run(app, host="127.0.0.1", port=ap.parse_args().port, log_level="info")
