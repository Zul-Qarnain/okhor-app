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
// Menu-bar extra (অ) + Settings window entry points; see
// Sources/SettingsWindow.swift. Harmless if a macOS version
// hides status items for background IMK bundles — the IMK
// controller's menu() carries the same entries.
OkhorShared.shared.installStatusItem()
CFRunLoopRun()
