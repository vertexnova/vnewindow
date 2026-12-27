/* Linked with --pre-js. Sends output and exit code to run_in_browser.py, and takes the test
 * arguments from the page address. Synchronous, so nothing is lost when a test aborts. */
if (typeof document != 'undefined') {
    var vnePost = function(path, text) {
        var request = new XMLHttpRequest();
        request.open('POST', path, false);
        request.send(text);
    };
    Module['arguments'] = new URLSearchParams(location.search).getAll('arg');
    Module['print'] = Module['printErr'] = function(text) { vnePost('/output', text); };
    Module['onExit'] = function(code) { vnePost('/exit', String(code)); };
    Module['onAbort'] = function(reason) {
        vnePost('/output', 'Aborted: ' + reason);
        vnePost('/exit', '1');
    };
    Module['preRun'] = [function() { ENV['VNE_XWIN_REQUIRE_BACKENDS'] = 'wasm'; }];
}
