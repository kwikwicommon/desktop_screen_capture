#include <flutter/encodable_value.h>
#include <flutter/method_call.h>
#include <flutter/method_channel.h>
#include <flutter/plugin_registrar_windows.h>
#include <flutter/standard_method_codec.h>
#include <windows.h>

#include <memory>
#include <string>

#include "capture_engine.h"
#include "display_enumerator.h"

namespace desktop_screen_capture_windows {
namespace {

using flutter::EncodableList;
using flutter::EncodableMap;
using flutter::EncodableValue;
using flutter::MethodCall;
using flutter::MethodChannel;
using flutter::MethodResult;

EncodableMap PermissionPayload(const std::string& type) {
  EncodableMap payload;
  payload[EncodableValue("type")] = EncodableValue(type);
  const bool supported = type == "screenRecording";
  payload[EncodableValue("state")] =
      EncodableValue(supported ? "granted" : "unsupported");
  payload[EncodableValue("message")] = EncodableValue(
      supported ? "" : "This permission is not managed on Windows.");
  payload[EncodableValue("requiresRestart")] = EncodableValue(false);
  return payload;
}

EncodableMap FeaturePayload(const std::string& feature,
                            const std::string& status = "available",
                            const std::string& message = "") {
  EncodableMap payload;
  payload[EncodableValue("feature")] = EncodableValue(feature);
  payload[EncodableValue("status")] = EncodableValue(status);
  payload[EncodableValue("message")] = EncodableValue(message);
  return payload;
}

EncodableValue CapabilitySnapshot() {
  EncodableList permissions;
  permissions.emplace_back(PermissionPayload("screenRecording"));

  EncodableList features;
  features.emplace_back(FeaturePayload("displayEnumeration"));
  features.emplace_back(FeaturePayload("windowEnumeration"));
  features.emplace_back(FeaturePayload("captureDisplay"));
  features.emplace_back(FeaturePayload("captureWindow"));
  features.emplace_back(FeaturePayload("captureRegion"));
  features.emplace_back(FeaturePayload("imageEncoding"));
  features.emplace_back(FeaturePayload(
      "nativeRegionSelection", "unsupported",
      "Interactive region selection requires the screenshot Agent."));

  EncodableMap payload;
  payload[EncodableValue("permissions")] = EncodableValue(permissions);
  payload[EncodableValue("features")] = EncodableValue(features);
  return MakeSuccess(EncodableValue(payload));
}

std::string PermissionTypeFromArguments(const EncodableMap* arguments) {
  if (arguments == nullptr) {
    return "screenRecording";
  }
  const auto* value = FindMapValue(*arguments, "type");
  if (value == nullptr) {
    return "screenRecording";
  }
  if (const auto* text = std::get_if<std::string>(value)) {
    return *text;
  }
  return "screenRecording";
}

}  // namespace

class WindowsCapturePlugin : public flutter::Plugin {
 public:
  static void RegisterWithRegistrar(flutter::PluginRegistrarWindows* registrar) {
    auto channel = std::make_unique<MethodChannel<EncodableValue>>(
        registrar->messenger(), "desktop_screen_capture/native",
        &flutter::StandardMethodCodec::GetInstance());

    auto plugin = std::make_unique<WindowsCapturePlugin>();
    WindowsCapturePlugin* plugin_pointer = plugin.get();

    channel->SetMethodCallHandler(
        [plugin_pointer](const MethodCall<EncodableValue>& call,
                         std::unique_ptr<MethodResult<EncodableValue>> result) {
          plugin_pointer->HandleMethodCall(call, std::move(result));
        });

    registrar->AddPlugin(std::move(plugin));
  }

  WindowsCapturePlugin() : engine_(&enumerator_) {}

  ~WindowsCapturePlugin() override = default;

 private:
  void HandleMethodCall(
      const MethodCall<EncodableValue>& call,
      std::unique_ptr<MethodResult<EncodableValue>> result) {
    const EncodableValue* arguments_value = call.arguments();
    const EncodableMap* arguments =
        arguments_value == nullptr
            ? nullptr
            : std::get_if<EncodableMap>(arguments_value);
    const std::string& method = call.method_name();

    if (method == "capture.listDisplays") {
      result->Success(MakeSuccess(enumerator_.ListDisplaysPayload()));
      return;
    }
    if (method == "capture.listWindows") {
      result->Success(MakeSuccess(enumerator_.ListWindowsPayload()));
      return;
    }
    if (method == "capture.captureDisplay") {
      result->Success(engine_.CaptureDisplayPayload(arguments));
      return;
    }
    if (method == "capture.captureWindow") {
      result->Success(engine_.CaptureWindowPayload(arguments));
      return;
    }
    if (method == "capture.captureRegion") {
      result->Success(engine_.CaptureRegionPayload(arguments));
      return;
    }
    if (method == "capture.selectRegion") {
      result->Success(MakeFailure(
          "unsupported",
          "Interactive region selection requires the screenshot Agent.",
          "Start a selection-only session with the screenshot Agent.",
          "", "unsupported", "notRecoverable"));
      return;
    }
    if (method == "capture.encodeImage") {
      result->Success(engine_.EncodeImagePayload(arguments));
      return;
    }
    if (method == "capability.queryPermissions") {
      result->Success(CapabilitySnapshot());
      return;
    }
    if (method == "capability.requestPermission") {
      result->Success(MakeSuccess(EncodableValue(
          PermissionPayload(PermissionTypeFromArguments(arguments)))));
      return;
    }

    result->NotImplemented();
  }

  DisplayEnumerator enumerator_;
  CaptureEngine engine_;
};

}  // namespace desktop_screen_capture_windows

void WindowsCapturePluginRegisterWithRegistrar(
    FlutterDesktopPluginRegistrarRef registrar) {
  desktop_screen_capture_windows::WindowsCapturePlugin::RegisterWithRegistrar(
      flutter::PluginRegistrarManager::GetInstance()
          ->GetRegistrar<flutter::PluginRegistrarWindows>(registrar));
}
