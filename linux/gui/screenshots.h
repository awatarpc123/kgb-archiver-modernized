// screenshots.h - the screenshot harness ("kgb-archiver --kgb-screenshots <dir>"): renders every window, dialog and menu
// of the program with QWidget::grab() into PNG files, for both languages and both colour schemes. Works only on the
// "offscreen" platform of Qt, so that no window is ever shown on a real screen.
#pragma once
#include <QString>

namespace Screenshots {
// returns 0 when every image was written and none of them is blank
int run(const QString &outDir);
}
