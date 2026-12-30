// UICornerstone C++ Binding — 示例：实例级组件包 + 可选映射表（CR20261228001）
// 许可证 MIT。支持 auto=<秒> 与 backend=<sdl3|sfml|raylib>（任意顺序）。
#include "UICornerstone.h"
#include "Control.h"
#include "auto_args.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

int main(int argc, char* argv[]) {
    const char* backend = "sdl3";
    const char* extra[] = {"backend="};
    uicorn_sample::AutoTimer autoTimer;
    int autoSeconds = autoTimer.parse(argc, argv, extra, 1);
    for (int i = 1; i < argc; ++i)
        if (std::strncmp(argv[i], "backend=", 8) == 0) backend = argv[i] + 8;

    auto ui = UICornerstone::UICornerstone::Create(
        UICornerstone::UICornerstone::Config{}
            .WithBackend(backend)
            .WithWindow("Component Package Sample", 640, 360));
    if (!ui) { std::printf("Create failed\n"); return 1; }

    const char* pkgJson = R"JSON({
      "format":"cornerstone.components","version":1,
      "meta":{"id":"sample.card","version":"1.0.0"},
      "components":{
        "Badge":{
          "props":{"text":{"type":"string","default":"Hi"}},
          "parts":{"txt":{"id":"txt","schema":"label","include":["caption","colors"]}},
          "template":{"type":"panel","rect":{"x":0,"y":0,"w":160,"h":32},
            "children":[{"type":"label","id":"txt","rect":{"x":0,"y":0,"w":160,"h":32},
              "caption":"{{text}}"}]}
        },
        "Card":{
          "template":{"type":"panel","rect":{"x":0,"y":0,"w":240,"h":64},
            "children":[{"type":"Badge","id":"badge","text":"Package Card",
              "rect":{"x":0,"y":0,"w":240,"h":64}}]}
        }
      }
    })JSON";
    const char* mapJson = R"JSON({
      "format":"cornerstone.component-map","version":1,
      "bindings":[{"package":"sample.card","packageVersion":"1.0.0",
        "map":{"Card":"App_Card"}}]
    })JSON";
    const char* layoutJson = R"JSON({
      "controls":[
        {"type":"App_Card","id":"card","rect":{"x":20,"y":20,"w":240,"h":64}},
        {"type":"Badge","id":"badge","rect":{"x":20,"y":100,"w":160,"h":32}}
      ]
    })JSON";

    auto pkg = ui->LoadComponentPackage(pkgJson);
    if (!pkg) {
        std::printf("LoadComponentPackage failed code=%d\n", pkg.errorCode);
        for (const auto& d : pkg.diagnostics) std::printf("  %s: %s\n", d.path.c_str(), d.message.c_str());
        return 1;
    }
    auto map = ui->BindComponentMap(mapJson);
    if (!map) {
        std::printf("BindComponentMap failed code=%d\n", map.errorCode);
        return 1;
    }
    if (!ui->LoadLayout(layoutJson) || !ui->FindControl("card").IsValid() ||
        !ui->FindControl("badge__txt").IsValid()) {
        std::printf("LoadLayout with component package failed\n");
        return 1;
    }
    std::printf("Loaded package %s@%s (%zu default bindings), map added %zu explicit bindings\n",
                pkg.package.c_str(), pkg.packageVersion.c_str(),
                pkg.bindings.size(), map.bindings.size());

    if (autoSeconds > 0) {
        using Clock = std::chrono::steady_clock;
        auto last = Clock::now();
        int frame = 0;
        while (!ui->IsQuitRequested()) {
            ui->ProcessEvents();
            if (autoTimer.expired()) break;
            auto now = Clock::now();
            double dt = std::chrono::duration<double>(now - last).count();
            last = now;
            if (dt > 0.1) dt = 0.1;
            ui->Update(dt);
            ui->Clear();
            ui->Render();
            ui->Present();
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            ++frame;
        }
        std::printf("[AUTO] done, %d frames\n", frame);
        ui->Shutdown();
        return 0;
    }
    return ui->Run([](double) {}, []() {});
}
