/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2022 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_UI_WINDOW_DEMO_H_
#define XWK_UI_WINDOW_DEMO_H_

#include <memory>
#include <string>

#include "xwk/ui/graphics_provider.h"
#include "xwk/ui/imgui_dialog.h"
#include "xwk/ui/imgui_drawer.h"
#include "xwk/ui/immediate_drawer.h"
#include "xwk/ui/presenter.h"
#include "xwk/ui/window.h"
#include "xwk/ui/window_listener.h"
#include "xwk/ui/windowed_app.h"

namespace xe {
namespace ui {

class WindowDemoApp : public WindowedApp {
 public:
  ~WindowDemoApp();

  bool OnInitialize() override;

 protected:
  explicit WindowDemoApp(WindowedAppContext& app_context,
                         const std::string_view name)
      : WindowedApp(app_context, name), window_listener_(app_context) {}

  virtual std::unique_ptr<GraphicsProvider> CreateGraphicsProvider() const = 0;

 private:
  class WindowDemoWindowListener final : public WindowListener,
                                         public WindowInputListener {
   public:
    explicit WindowDemoWindowListener(WindowedAppContext& app_context)
        : app_context_(app_context) {}

    void OnClosing(UIEvent& e) override;

    void OnKeyDown(KeyEvent& e) override;

   private:
    WindowedAppContext& app_context_;
  };

  class WindowDemoDialog final : public ImGuiDialog {
   public:
    explicit WindowDemoDialog(ImGuiDrawer* imgui_drawer)
        : ImGuiDialog(imgui_drawer) {}

   protected:
    void OnDraw(ImGuiIO& io) override;
  };

  WindowDemoWindowListener window_listener_;
  std::unique_ptr<GraphicsProvider> graphics_provider_;
  std::unique_ptr<Window> window_;
  std::unique_ptr<Presenter> presenter_;
  std::unique_ptr<ImmediateDrawer> immediate_drawer_;
  std::unique_ptr<ImGuiDrawer> imgui_drawer_;
  std::unique_ptr<WindowDemoDialog> demo_dialog_;
};

}  // namespace ui
}  // namespace xe

#endif  // XWK_UI_WINDOW_DEMO_H_
