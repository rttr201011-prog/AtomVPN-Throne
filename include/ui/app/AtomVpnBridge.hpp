#pragma once

#include <QObject>
#include <QString>

class QMainWindow;
class QToolBar;
class QWidget;
class QToolButton;

namespace AtomVpn {

struct UserSession {
    QString token;
    QString accountId;
    QString name;
    QString login;
    QString email;
    QString tariff;
    QString expiresAt;
    QString subUrl;
    double usedGb = 0.0;
    double totalGb = 5.0;
    bool remember = true;
    bool advancedMode = false;
};

UserSession LoadSession();
void SaveSession(const UserSession &s);
void ClearSession();

void ApplySoftBentoTheme(QMainWindow *window);
void SetupAtomVpnIntegration(QMainWindow *window,
                             QToolButton *btnTesting,
                             QToolButton *btnRouting,
                             QToolButton *btnTools);

} // namespace AtomVpn
