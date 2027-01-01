// Runs inside KWin. Tells hazza_camera_fix.py whether the game is the active window and, while it is, that the cursor moved
// (the game holds the cursor still while you steer the camera, so a moving cursor means a menu is open).
var game = false, sent = 0;
function tell(what, value) { value === undefined ? callDBus("org.hazza.CameraFix", "/", "org.hazza.CameraFix", what) : callDBus("org.hazza.CameraFix", "/", "org.hazza.CameraFix", what, value); }
function isGame(w) {
    if (!w) return false;
    var c = String(w.resourceClass).toLowerCase();
    return c === "steam_app_3564740" || c === "wwm.exe" || (c.indexOf("steam_app_") === 0 && /where winds meet/i.test(w.caption));
}
function check(w) { game = isGame(w); tell("Front", game); }
workspace.windowActivated.connect(check);
workspace.cursorPosChanged.connect(function () {
    if (!game) return;
    var t = Date.now();
    if (t - sent < 15) return;
    sent = t;
    tell("Cursor");
});
check(workspace.activeWindow);
