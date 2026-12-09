#include "ui/window.hpp"

#include <QApplication>
#include <QStyleFactory>
#include <cstdio>
#include <new>

namespace {

class Application : public QApplication {
  public:
    using QApplication::QApplication;

    bool notify(QObject* receiver, QEvent* event) override {
        try {
            return QApplication::notify(receiver, event);
        } catch (const std::bad_alloc&) {
            std::fputs("Gomoku could not complete that action because memory is low.\n", stderr);
            return false;
        }
    }
};

} // namespace

int main(int argc, char* argv[]) {
    try {
        Application app(argc, argv);
        app.setApplicationName("Gomoku");
        app.setStyle(QStyleFactory::create("Fusion"));
        gomoku::Window window;
        window.show();
        return app.exec();
    } catch (const std::bad_alloc&) {
        std::fputs("Gomoku could not start because memory is exhausted.\n", stderr);
        return 1;
    }
}
