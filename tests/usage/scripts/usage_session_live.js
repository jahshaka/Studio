// usage.session_live's session (USAGE-STATS-1 stage 2): run over MCP as ONE run_script by test_usage_session_live.cpp
// (an MCP session keeps its event loop, so the app.quit that follows reaches shutdown step 1). Its last value is the
// answer the driver checks: the session door opened, the "world" template created, then closed.
var opened = usage.setEnabled(true);
var guid = project.create("usage live", { template: "world" });
var closed = project.close({ discard: true });
JSON.stringify({ opened: opened === true, created: typeof guid === "string" && guid.length > 0, closed: closed === true });
