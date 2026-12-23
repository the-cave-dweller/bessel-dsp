// The file dialogs of the shell, through xdg-desktop-portal: on a phone they
// are the ones made for its screen, which the dialog of Qt is not.
#pragma once
#include <QStringList>
#include <functional>

namespace portal {

struct Files {
    bool save = false;
    QString title;
    QString name;           // offered when saving
    QStringList extensions; // with their dot
    bool several = false;
};

// done gets the paths, none when dismissed. missing is called instead when
// there is no portal to ask.
void files(const Files& what, std::function<void(const QStringList&)> done, std::function<void()> missing);

} // namespace portal
