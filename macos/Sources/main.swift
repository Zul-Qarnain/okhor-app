import Cocoa
import InputMethodKit

// Okhor input method entry point: register the IMKServer
// named by Info.plist (InputMethodConnectionName) with the
// bundle's controller class, then run the main loop. The
// server is a background-only app (LSBackgroundOnly).
let bundleId = Bundle.main.bundleIdentifier ?? "com.okhor.inputmethod"
let connectionName = (Bundle.main.object(forInfoDictionaryKey: "InputMethodConnectionName") as? String)
    ?? "com.okhor.inputmethod_Connection"

_ = NSApplication.shared
let server = IMKServer(name: connectionName, bundleIdentifier: bundleId)
// The controller class is resolved by IMKServer from the
// bundle Info.plist key InputMethodServerControllerClass
// (OkhorIMKController) on first activation by a client app.
_ = server
// v0.6.0: no menu-bar extra / Swift settings window — this
// bundle is a minimal IMK registration shim over the Blood
// bridge. The settings GUI is the Blood pkg/ui binary
// (okhor-gui) shipped beside this bundle in the zip.
CFRunLoopRun()
