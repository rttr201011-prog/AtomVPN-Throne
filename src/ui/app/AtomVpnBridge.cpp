#include "include/ui/app/AtomVpnBridge.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QProgressBar>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleFactory>
#include <QSysInfo>
#include <QTextBrowser>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QtMath>
#include <functional>

#include "include/configs/sub/GroupUpdater.hpp"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/EngineEvents.h"
#include "include/engine/services/GroupService.h"
#include "include/ui/mainwindow.h"

namespace AtomVpn {

static const char *kSiteBase = "https://169-40-37-157.sslip.io:8080";

static QNetworkRequest makeApiRequest(const QString &path, const QString &bearer = {}) {
    QNetworkRequest req(QUrl(QString::fromLatin1(kSiteBase) + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    if (!bearer.isEmpty()) {
        req.setRawHeader("Authorization", ("Bearer " + bearer).toUtf8());
    }
    return req;
}

UserSession LoadSession() {
    QSettings st("AtomVPN", "ThroneClient");
    UserSession s;
    s.remember = st.value("remember", true).toBool();
    s.advancedMode = st.value("advancedMode", false).toBool();
    if (s.remember) {
        s.token = st.value("token").toString();
        s.accountId = st.value("accountId").toString();
        s.name = st.value("name").toString();
        s.login = st.value("login").toString();
        s.email = st.value("email").toString();
        s.tariff = st.value("tariff", "Старт").toString();
        s.expiresAt = st.value("expiresAt").toString();
        s.subUrl = st.value("subUrl").toString();
        s.usedGb = st.value("usedGb", 0.0).toDouble();
        s.totalGb = st.value("totalGb", 5.0).toDouble();
    }
    return s;
}

void SaveSession(const UserSession &s) {
    QSettings st("AtomVPN", "ThroneClient");
    st.setValue("remember", s.remember);
    st.setValue("advancedMode", s.advancedMode);
    if (s.remember) {
        st.setValue("token", s.token);
        st.setValue("accountId", s.accountId);
        st.setValue("name", s.name);
        st.setValue("login", s.login);
        st.setValue("email", s.email);
        st.setValue("tariff", s.tariff);
        st.setValue("expiresAt", s.expiresAt);
        st.setValue("subUrl", s.subUrl);
        st.setValue("usedGb", s.usedGb);
        st.setValue("totalGb", s.totalGb);
    } else {
        st.remove("token");
    }
}

void ClearSession() {
    QSettings st("AtomVPN", "ThroneClient");
    st.remove("token");
}

void ApplySoftBentoTheme(QMainWindow *window) {
    if (!window) return;
    if (auto *fusion = QStyleFactory::create("Fusion")) {
        QApplication::setStyle(fusion);
    }
    window->setWindowTitle("AtomVPN");
    window->setWindowIcon(QIcon(":/Throne/atom-icon.jpg"));
    // Note: Do NOT set font-family on QMainWindow in QSS to avoid Qt FontChange repolish recursion.
    window->setStyleSheet(R"(
        QMainWindow, QDialog, QMessageBox { background-color: #EEF2F7; color: #0F172A; }
        QLabel, QCheckBox, QMessageBox QLabel { color: #0F172A; }
        QWidget#atomShell, QWidget#atomContent { background-color: #EEF2F7; }
        QFrame#atomSidebar {
            background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 22px;
        }
        QFrame#atomCard {
            background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 20px;
        }
        QFrame#atomServerCard {
            background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 16px;
        }
        QFrame#atomServerCard[active="true"] {
            background-color: #EFF6FF; border: 2px solid #1E40AF;
        }
        QFrame#atomNavGroup {
            background-color: #E6ECFA; border: 1px solid #DCE4F5; border-radius: 16px;
        }
        QPushButton#atomNavBtn {
            background-color: transparent; color: #334155; border: 1px solid transparent;
            border-radius: 12px; padding: 10px 14px; text-align: left; font-size: 13px; font-weight: 600;
        }
        QPushButton#atomNavBtn:hover { background-color: #FFFFFF; color: #1E40AF; border-color: #CBD5E1; }
        QPushButton#atomNavBtn[active="true"] {
            background-color: #1E40AF; color: #FFFFFF; border: 1px solid #1E40AF; font-weight: 700;
        }
        QPushButton {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;
            border-radius: 12px; padding: 9px 16px; font-weight: 600;
        }
        QPushButton:hover { background-color: #E0E7FF; color: #1E40AF; border-color: #93C5FD; }
        QPushButton#atomPrimaryBtn {
            background-color: #1E40AF; color: #FFFFFF; border: 1px solid #1E40AF;
            font-weight: 700; border-radius: 12px; padding: 9px 18px;
        }
        QPushButton#atomPrimaryBtn:hover { background-color: #1D4ED8; border-color: #1D4ED8; }
        QCheckBox { color: #0F172A; spacing: 10px; font-size: 14px; }
        QCheckBox::indicator {
            width: 18px; height: 18px; border: 2px solid #64748B; border-radius: 5px; background-color: #FFFFFF;
        }
        QCheckBox::indicator:checked {
            background-color: #1E40AF; border: 2px solid #1E40AF;
        }
        QPushButton#atomPowerBtn {
            background-color: #1E40AF; color: #FFFFFF; border: 6px solid #DBEAFE;
            border-radius: 90px; font-size: 44px; font-weight: 700;
        }
        QPushButton#atomPowerBtn:hover { background-color: #1D4ED8; border-color: #BFDBFE; }
        QPushButton#atomPowerBtn[connected="true"] {
            background-color: #16A34A; border: 6px solid #DCFCE7;
        }
        QPushButton#atomPowerBtn[connected="true"]:hover {
            background-color: #15803D; border-color: #BBF7D0;
        }
        QLineEdit, QTextBrowser, QTextEdit {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;
            border-radius: 12px; padding: 9px 12px;
        }
        QProgressBar {
            background-color: #E2E8F0; border: none; border-radius: 5px; height: 10px; text-align: center;
        }
        QProgressBar::chunk { background-color: #1E40AF; border-radius: 5px; }
        QScrollArea { border: none; background-color: #EEF2F7; }
        QScrollArea > QWidget > QWidget { background-color: #EEF2F7; }
        QLabel#atomH1 { font-size: 26px; font-weight: 800; color: #0F172A; }
        QLabel#atomMuted { color: #64748B; font-size: 13px; }
        QLabel#atomBadge {
            background-color: #E0E7FF; color: #1E40AF; border-radius: 10px;
            padding: 3px 10px; font-size: 12px; font-weight: 700;
        }
    )");
}

static void upsertAtomSubscriptionGroup(const QString &subUrl) {
    if (QUrl(subUrl).scheme() != "https" || !Configs::dataManager || !Configs::dataManager->groupsRepo) return;
    int targetGroupId = -1;
    for (const int id : Configs::dataManager->groupsRepo->GetAllGroupIds()) {
        auto g = Configs::dataManager->groupsRepo->GetGroup(id);
        if (g && (g->name == "AtomVPN" || g->url == subUrl)) {
            targetGroupId = id;
            if (g->url != subUrl) {
                g->url = subUrl;
                Configs::dataManager->groupsRepo->Save(g);
            }
            break;
        }
    }
    if (targetGroupId < 0) {
        auto g = Configs::GroupsRepo::NewGroup();
        g->name = "AtomVPN";
        g->url = subUrl;
        Configs::dataManager->groupsRepo->AddGroup(g);
        targetGroupId = g->id;
    }
    if (targetGroupId >= 0) {
        Subscription::updater()->RefreshGroup(targetGroupId, nullptr, Subscription::GroupUpdater::Surface::Log);
    }
}

static void repolishWidget(QWidget *w) {
    if (!w) return;
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

class AtomOrbWidget : public QWidget {
public:
    explicit AtomOrbWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setFixedSize(220, 220);
        setCursor(Qt::PointingHandCursor);
        auto *anim = new QTimer(this);
        connect(anim, &QTimer::timeout, this, [this] {
            if (!m_connected) return;
            m_phase += 0.065;
            if (m_phase > 628.3185) m_phase = 0.0;
            update();
        });
        anim->start(33);
    }

    void setConnected(bool c) {
        if (m_connected != c) {
            m_connected = c;
            update();
        }
    }
    bool isConnected() const { return m_connected; }
    std::function<void()> onClicked;

protected:
    void enterEvent(QEnterEvent *) override { m_hover = true; update(); }
    void leaveEvent(QEvent *) override { m_hover = false; update(); }
    void mousePressEvent(QMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton && onClicked) onClicked();
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QPointF center(width() / 2.0, height() / 2.0);
        const QColor accent = m_connected ? QColor("#16A34A") : QColor("#0F172A");
        const QColor glow = m_connected ? QColor(22, 163, 74, m_hover ? 52 : 34)
                                        : QColor(30, 64, 175, m_hover ? 32 : 16);

        // Soft pulsing outer halo
        const double pulse = 1.0 + 0.04 * qSin(m_phase * 2.0);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(center, 94.0 * pulse, 94.0 * pulse);

        // Clean white Bento orb card
        p.setBrush(QColor("#FFFFFF"));
        p.setPen(QPen(m_connected ? QColor("#86EFAC") : QColor("#DBEAFE"), 3.0));
        p.drawEllipse(center, 78.0, 78.0);

        // 3 rotating elliptical atom orbits
        for (int i = 0; i < 3; ++i) {
            p.save();
            p.translate(center);
            p.rotate(i * 60.0 + (m_connected ? m_phase * 14.0 : m_phase * 5.0));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(accent, 2.4));
            p.drawEllipse(QPointF(0, 0), 54.0, 21.0);

            // Orbiting electron
            const double ang = m_phase * (1.8 + i * 0.35) + i * 2.094;
            const QPointF electron(54.0 * qCos(ang), 21.0 * qSin(ang));
            p.setPen(Qt::NoPen);
            p.setBrush(m_connected ? QColor("#22C55E") : QColor("#3B82F6"));
            p.drawEllipse(electron, 4.8, 4.8);
            p.restore();
        }

        // Nucleus
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawEllipse(center, 11.0, 11.0);
        p.setBrush(QColor("#FFFFFF"));
        p.drawEllipse(center + QPointF(-3.0, -3.0), 3.0, 3.0);
    }

private:
    bool m_connected = false;
    bool m_hover = false;
    double m_phase = 0.0;
};

void SetupAtomVpnIntegration(QMainWindow *window,
                             QToolButton *btnTesting,
                             QToolButton *btnRouting,
                             QToolButton *btnTools) {
    if (!window) return;
    auto *mw = qobject_cast<MainWindow *>(window);
    ApplySoftBentoTheme(window);
    window->showMaximized();

    auto *nam = new QNetworkAccessManager(window);
    auto *session = new UserSession(LoadSession());
    auto *selectedProfileId = new int(-1);
    auto *connectedSinceMs = new qint64(0);

    // Preserve original Throne UI in rootStack page 1 (hidden)
    QWidget *throneCentral = window->takeCentralWidget();
    QList<QToolBar *> throneToolBars = window->findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly);

    auto *rootStack = new QStackedWidget(window);
    auto *atomShell = new QWidget(rootStack);
    atomShell->setObjectName("atomShell");
    rootStack->addWidget(atomShell);
    if (throneCentral) {
        rootStack->addWidget(throneCentral);
    }
    window->setCentralWidget(rootStack);

    // Match the website's desktop layout: persistent left navigation and content to the right.
    auto *shellLay = new QHBoxLayout(atomShell);
    shellLay->setContentsMargins(20, 16, 20, 16);
    shellLay->setSpacing(14);

    // === CONTENT STACK ===
    auto *pages = new QStackedWidget(atomShell);
    pages->setObjectName("atomContent");
    // === LEFT NAVIGATION ===
    auto *sidebar = new QFrame(atomShell);
    sidebar->setObjectName("atomSidebar");
    sidebar->setFixedWidth(238);
    auto *sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(16, 20, 16, 16);
    sideLay->setSpacing(12);

    auto *brandRow = new QHBoxLayout();
    auto *brandIcon = new QLabel(sidebar);
    brandIcon->setFixedSize(38, 38);
    brandIcon->setPixmap(QPixmap(":/Throne/atom-icon.jpg").scaled(38, 38, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *brandLbl = new QLabel("AtomVPN", sidebar);
    brandLbl->setStyleSheet("font-size: 18px; font-weight: 800; color: #1E40AF; letter-spacing: -0.5px;");
    auto *sideDot = new QLabel("●", sidebar);
    sideDot->setStyleSheet("color: #94A3B8; font-size: 12px;");
    brandRow->addWidget(brandIcon);
    brandRow->addWidget(brandLbl, 1);
    brandRow->addWidget(sideDot);
    sideLay->addLayout(brandRow);
    sideLay->addSpacing(18);

    auto makeNavBtn = [sidebar](const QString &text) {
        auto *b = new QPushButton(text, sidebar);
        b->setObjectName("atomNavBtn");
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };

    auto *navGroup = new QFrame(sidebar);
    navGroup->setObjectName("atomNavGroup");
    auto *navGroupLay = new QVBoxLayout(navGroup);
    navGroupLay->setContentsMargins(4, 4, 4, 4);
    navGroupLay->setSpacing(4);
    auto *navHome = makeNavBtn("Главная");
    auto *navServers = makeNavBtn("Серверы");
    auto *navSupport = makeNavBtn("Поддержка ИИ");
    auto *navHelp = makeNavBtn("Помощь");
    auto *navSettings = makeNavBtn("Настройки");
    navGroupLay->addWidget(navHome);
    navGroupLay->addWidget(navServers);
    navGroupLay->addWidget(navSupport);
    navGroupLay->addWidget(navHelp);
    navGroupLay->addWidget(navSettings);
    sideLay->addWidget(navGroup);
    sideLay->addStretch();

    auto *navProfile = makeNavBtn("Профиль");
    navProfile->setObjectName("atomPrimaryBtn");
    sideLay->addWidget(navProfile);

    shellLay->addWidget(sidebar);
    shellLay->addWidget(pages, 1);

    // --- PAGE 0: ГЛАВНАЯ ---
    auto *pageHome = new QWidget(pages);
    auto *homeLay = new QVBoxLayout(pageHome);
    homeLay->setContentsMargins(24, 16, 24, 16);
    homeLay->setSpacing(18);
    homeLay->addStretch(1);

    auto *statusTitle = new QLabel("ОТКЛЮЧЁН", pageHome);
    statusTitle->setAlignment(Qt::AlignCenter);
    statusTitle->setStyleSheet("font-size: 28px; font-weight: 800; color: #0F172A; letter-spacing: 1px;");
    auto *statusSub = new QLabel("Нажмите на кнопку ниже для подключения", pageHome);
    statusSub->setAlignment(Qt::AlignCenter);
    statusSub->setObjectName("atomMuted");
    homeLay->addWidget(statusTitle);
    homeLay->addWidget(statusSub);

    auto *powerOrb = new AtomOrbWidget(pageHome);
    homeLay->addWidget(powerOrb, 0, Qt::AlignCenter);
    auto *powerBtn = new QPushButton("Подключить VPN", pageHome);
    powerBtn->setObjectName("atomPrimaryBtn");
    powerBtn->setMinimumWidth(210);
    powerBtn->setCursor(Qt::PointingHandCursor);
    homeLay->addWidget(powerBtn, 0, Qt::AlignCenter);
    homeLay->addStretch(1);

    // Selected server Bento card
    auto *srvCard = new QFrame(pageHome);
    srvCard->setObjectName("atomCard");
    srvCard->setMaximumWidth(620);
    auto *srvCardLay = new QHBoxLayout(srvCard);
    srvCardLay->setContentsMargins(20, 16, 20, 16);
    auto *srvInfoCol = new QVBoxLayout();
    auto *srvNameLbl = new QLabel("Сервер не выбран", srvCard);
    srvNameLbl->setStyleSheet("font-size: 16px; font-weight: 700; color: #0F172A;");
    auto *srvProtoLbl = new QLabel("VLESS • Reality • Синхронизируйте подписку", srvCard);
    srvProtoLbl->setObjectName("atomMuted");
    srvInfoCol->addWidget(srvNameLbl);
    srvInfoCol->addWidget(srvProtoLbl);
    auto *srvPingLbl = new QLabel("— мс", srvCard);
    srvPingLbl->setStyleSheet("font-size: 14px; font-weight: 700; color: #16A34A;");
    auto *srvChangeBtn = new QPushButton("Локации →", srvCard);
    srvCardLay->addLayout(srvInfoCol, 1);
    srvCardLay->addWidget(srvPingLbl);
    srvCardLay->addSpacing(10);
    srvCardLay->addWidget(srvChangeBtn);
    homeLay->addWidget(srvCard, 0, Qt::AlignHCenter);

    // Bottom stats Bento card
    auto *statsCard = new QFrame(pageHome);
    statsCard->setObjectName("atomCard");
    statsCard->setMaximumWidth(620);
    auto *statsLay = new QHBoxLayout(statsCard);
    statsLay->setContentsMargins(20, 14, 20, 14);
    statsLay->setSpacing(20);

    auto *trCol = new QVBoxLayout();
    auto *trHead = new QHBoxLayout();
    auto *trTitle = new QLabel("Трафик за месяц", statsCard);
    trTitle->setObjectName("atomMuted");
    auto *trVal = new QLabel("0.0 из 5.0 ГБ", statsCard);
    trVal->setStyleSheet("font-weight: 700; color: #0F172A;");
    trHead->addWidget(trTitle);
    trHead->addStretch();
    trHead->addWidget(trVal);
    auto *trBar = new QProgressBar(statsCard);
    trBar->setRange(0, 100);
    trBar->setValue(0);
    trBar->setTextVisible(false);
    trCol->addLayout(trHead);
    trCol->addWidget(trBar);

    auto *tmCol = new QVBoxLayout();
    auto *tmTitle = new QLabel("Время", statsCard);
    tmTitle->setObjectName("atomMuted");
    auto *tmVal = new QLabel("00:00:00", statsCard);
    tmVal->setStyleSheet("font-size: 18px; font-weight: 800; color: #0F172A;");
    tmCol->addWidget(tmTitle);
    tmCol->addWidget(tmVal);

    auto *dlCol = new QVBoxLayout();
    auto *dlTitle = new QLabel("Задержка", statsCard);
    dlTitle->setObjectName("atomMuted");
    auto *dlVal = new QLabel("— мс", statsCard);
    dlVal->setStyleSheet("font-size: 18px; font-weight: 800; color: #1E40AF;");
    dlCol->addWidget(dlTitle);
    dlCol->addWidget(dlVal);

    statsLay->addLayout(trCol, 2);
    statsLay->addLayout(tmCol, 1);
    statsLay->addLayout(dlCol, 1);
    homeLay->addWidget(statsCard, 0, Qt::AlignHCenter);
    pages->addWidget(pageHome);

    // --- PAGE 1: СЕРВЕРЫ ---
    auto *pageServers = new QWidget(pages);
    auto *srvsLay = new QVBoxLayout(pageServers);
    srvsLay->setContentsMargins(12, 8, 12, 8);
    srvsLay->setSpacing(14);

    auto *srvsTop = new QHBoxLayout();
    auto *srvsH1 = new QLabel("СЕРВЕРЫ", pageServers);
    srvsH1->setObjectName("atomH1");
    auto *srvSearch = new QLineEdit(pageServers);
    srvSearch->setPlaceholderText("Поиск страны или сервера...");
    srvSearch->setMaximumWidth(280);
    auto *autoPickBtn = new QPushButton("Автовыбор", pageServers);
    autoPickBtn->setObjectName("atomPrimaryBtn");
    auto *refreshSrvBtn = new QPushButton("Обновить", pageServers);
    srvsTop->addWidget(srvsH1);
    srvsTop->addStretch();
    srvsTop->addWidget(srvSearch);
    srvsTop->addWidget(autoPickBtn);
    srvsTop->addWidget(refreshSrvBtn);
    srvsLay->addLayout(srvsTop);

    auto *srvScroll = new QScrollArea(pageServers);
    srvScroll->setWidgetResizable(true);
    auto *srvGridHost = new QWidget(srvScroll);
    srvGridHost->setStyleSheet("background: transparent;");
    auto *srvGrid = new QGridLayout(srvGridHost);
    srvGrid->setContentsMargins(0, 0, 8, 0);
    srvGrid->setSpacing(12);
    srvScroll->setWidget(srvGridHost);
    srvsLay->addWidget(srvScroll, 1);
    pages->addWidget(pageServers);

    // --- PAGE 2: ПОДДЕРЖКА (ИИ) ---
    auto *pageSupport = new QWidget(pages);
    auto *supLay = new QVBoxLayout(pageSupport);
    supLay->setContentsMargins(12, 8, 12, 8);
    supLay->setSpacing(12);

    auto *supH1 = new QLabel("ПОДДЕРЖКА (ИИ-ПОМОЩНИК)", pageSupport);
    supH1->setObjectName("atomH1");
    supLay->addWidget(supH1);

    auto *supCard = new QFrame(pageSupport);
    supCard->setObjectName("atomCard");
    auto *supCardLay = new QVBoxLayout(supCard);
    supCardLay->setContentsMargins(18, 18, 18, 18);
    supCardLay->setSpacing(12);

    auto *supChat = new QTextBrowser(supCard);
    supChat->setHtml("<p><b>AtomVPN ИИ:</b> Здравствуйте! Помогу с подключением, тарифами, подпиской и настройкой AtomVPN.</p>");
    supCardLay->addWidget(supChat, 1);

    auto *supRow = new QHBoxLayout();
    auto *supInput = new QLineEdit(supCard);
    supInput->setPlaceholderText("Напишите ваш вопрос про AtomVPN...");
    auto *supSend = new QPushButton("Отправить", supCard);
    supSend->setObjectName("atomPrimaryBtn");
    supRow->addWidget(supInput, 1);
    supRow->addWidget(supSend);
    supCardLay->addLayout(supRow);
    supLay->addWidget(supCard, 1);
    pages->addWidget(pageSupport);

    // --- PAGE 3: ПОМОЩЬ (FAQ) ---
    auto *pageHelp = new QWidget(pages);
    auto *helpLay = new QVBoxLayout(pageHelp);
    helpLay->setContentsMargins(12, 8, 12, 8);
    helpLay->setSpacing(14);

    auto *helpH1 = new QLabel("ПОМОЩЬ И ИНСТРУКЦИИ", pageHelp);
    helpH1->setObjectName("atomH1");
    helpLay->addWidget(helpH1);

    auto *helpScroll = new QScrollArea(pageHelp);
    helpScroll->setWidgetResizable(true);
    auto *helpHost = new QWidget(helpScroll);
    helpHost->setStyleSheet("background: transparent;");
    auto *helpList = new QVBoxLayout(helpHost);
    helpList->setSpacing(10);

    struct FaqItem { QString q; QString a; };
    const QList<FaqItem> faqs = {
        {"Как включить VPN в первый раз?", "1) Войдите в аккаунт на вкладке «Профиль». 2) Выберите сервер на вкладке «Серверы» или нажмите главную кнопку на «Главной»."},
        {"Как синхронизировать подписку после оплаты на сайте или в Telegram-боте?", "Откройте «Серверы» и нажмите «↻ Обновить» либо «Профиль» → «Синхронизировать подписку»."},
        {"VPN подключился, но сайты не открываются — что делать?", "Откройте «Настройки» и включите «Системный прокси» (для браузеров) или «TUN-режим» (для всего трафика и игр)."},
        {"Чем отличается системный прокси от TUN-режима?", "Системный прокси работает с программами, которые используют настройки прокси Windows. TUN-режим направляет через VPN весь трафик устройства с учётом правил маршрутизации."}
    };
    for (const auto &item : faqs) {
        auto *card = new QFrame(helpHost);
        card->setObjectName("atomCard");
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 14, 18, 14);
        auto *qBtn = new QPushButton(item.q + "  ▾", card);
        qBtn->setStyleSheet("border: none; text-align: left; font-size: 15px; font-weight: 700; padding: 2px; background: transparent;");
        qBtn->setCursor(Qt::PointingHandCursor);
        auto *aLbl = new QLabel(item.a, card);
        aLbl->setWordWrap(true);
        aLbl->setObjectName("atomMuted");
        aLbl->setVisible(false);
        QObject::connect(qBtn, &QPushButton::clicked, aLbl, [aLbl] { aLbl->setVisible(!aLbl->isVisible()); });
        cl->addWidget(qBtn);
        cl->addWidget(aLbl);
        helpList->addWidget(card);
    }
    helpList->addStretch();
    helpScroll->setWidget(helpHost);
    helpLay->addWidget(helpScroll, 1);
    pages->addWidget(pageHelp);

    // --- PAGE 4: НАСТРОЙКИ ---
    auto *pageSettings = new QWidget(pages);
    auto *setLay = new QVBoxLayout(pageSettings);
    setLay->setContentsMargins(12, 8, 12, 8);
    setLay->setSpacing(14);

    auto *setH1 = new QLabel("НАСТРОЙКИ", pageSettings);
    setH1->setObjectName("atomH1");
    setLay->addWidget(setH1);

    auto *setScroll = new QScrollArea(pageSettings);
    setScroll->setWidgetResizable(true);
    auto *setHost = new QWidget(setScroll);
    setHost->setStyleSheet("background: transparent;");
    auto *setHostLay = new QVBoxLayout(setHost);
    setHostLay->setContentsMargins(0, 0, 8, 0);
    setHostLay->setSpacing(14);

    auto *setCard1 = new QFrame(setHost);
    setCard1->setObjectName("atomCard");
    auto *sc1 = new QVBoxLayout(setCard1);
    sc1->setContentsMargins(20, 16, 20, 16);
    sc1->setSpacing(12);
    auto *sc1Title = new QLabel("Подключение", setCard1);
    sc1Title->setStyleSheet("font-size: 15px; font-weight: 700; color: #0F172A;");
    auto *chkSysProxy = new QCheckBox("Системный прокси Windows (браузеры и программы)", setCard1);
    auto *chkTun = new QCheckBox("Раздельное туннелирование (весь трафик + выбор приложений в обход VPN)", setCard1);
    auto *splitAppsBtn = new QPushButton("Выбрать приложения в обход VPN...", setCard1);
    auto *chkAutoStart = new QCheckBox("Включать VPN автоматически при запуске", setCard1);
    if (Configs::dataManager && Configs::dataManager->settingsRepo) {
        chkSysProxy->setChecked(Configs::dataManager->settingsRepo->spmode_system_proxy);
        chkTun->setChecked(Configs::dataManager->settingsRepo->spmode_vpn);
    }
    QSettings atomSet("AtomVPN", "ThroneClient");
    chkAutoStart->setChecked(atomSet.value("autoConnect", false).toBool());
    QObject::connect(chkAutoStart, &QCheckBox::toggled, window, [](bool on) {
        QSettings("AtomVPN", "ThroneClient").setValue("autoConnect", on);
    });
    sc1->addWidget(sc1Title);
    sc1->addWidget(chkSysProxy);
    sc1->addWidget(chkTun);
    sc1->addWidget(splitAppsBtn, 0, Qt::AlignLeft);
    sc1->addWidget(chkAutoStart);
    setHostLay->addWidget(setCard1);

    auto *setCard2 = new QFrame(setHost);
    setCard2->setObjectName("atomCard");
    auto *sc2 = new QVBoxLayout(setCard2);
    sc2->setContentsMargins(20, 16, 20, 16);
    sc2->setSpacing(12);
    auto *sc2Title = new QLabel("Раздельное туннелирование", setCard2);
    sc2Title->setStyleSheet("font-size: 15px; font-weight: 700; color: #0F172A;");
    auto *chkBypassRu = new QCheckBox("Сайты без VPN: российские сайты (.ru, банки, Госуслуги) напрямую", setCard2);
    chkBypassRu->setChecked(atomSet.value("bypassRu", true).toBool());
    QObject::connect(chkBypassRu, &QCheckBox::toggled, window, [](bool on) {
        QSettings("AtomVPN", "ThroneClient").setValue("bypassRu", on);
    });
    auto *chkLanBypass = new QCheckBox("Локальная сеть напрямую (принтеры и домашние устройства)", setCard2);
    chkLanBypass->setChecked(true);
    sc2->addWidget(sc2Title);
    sc2->addWidget(chkBypassRu);
    sc2->addWidget(chkLanBypass);
    setHostLay->addWidget(setCard2);

    auto *setCard3 = new QFrame(setHost);
    setCard3->setObjectName("atomCard");
    auto *sc3 = new QVBoxLayout(setCard3);
    sc3->setContentsMargins(20, 16, 20, 16);
    sc3->setSpacing(12);
    auto *sc3Title = new QLabel("Окно и внешний вид", setCard3);
    sc3Title->setStyleSheet("font-size: 15px; font-weight: 700; color: #0F172A;");
    auto *chkFullscreen = new QCheckBox("Открывать приложение на весь экран при запуске", setCard3);
    chkFullscreen->setChecked(true);
    auto *chkTrayClose = new QCheckBox("Сворачивать в трей при закрытии окна", setCard3);
    chkTrayClose->setChecked(Configs::dataManager && Configs::dataManager->settingsRepo ? Configs::dataManager->settingsRepo->flag_tray : false);
    sc3->addWidget(sc3Title);
    sc3->addWidget(chkFullscreen);
    sc3->addWidget(chkTrayClose);
    setHostLay->addWidget(setCard3);
    setHostLay->addStretch();
    setScroll->setWidget(setHost);
    setLay->addWidget(setScroll, 1);
    pages->addWidget(pageSettings);

    // --- PAGE 5: ПРОФИЛЬ И ВХОД ---
    auto *pageProfile = new QWidget(pages);
    auto *profLay = new QVBoxLayout(pageProfile);
    profLay->setContentsMargins(12, 8, 12, 8);
    profLay->setSpacing(14);

    auto *profH1 = new QLabel("ПРОФИЛЬ", pageProfile);
    profH1->setObjectName("atomH1");
    profLay->addWidget(profH1);

    auto *profStack = new QStackedWidget(pageProfile);
    profLay->addWidget(profStack, 1);

    // Profile subpage 0: Login / Register
    auto *authBox = new QWidget(profStack);
    auto *authWrap = new QVBoxLayout(authBox);
    authWrap->addStretch();
    auto *authCard = new QFrame(authBox);
    authCard->setObjectName("atomCard");
    authCard->setMaximumWidth(460);
    auto *ac = new QVBoxLayout(authCard);
    ac->setContentsMargins(24, 24, 24, 24);
    ac->setSpacing(12);

    auto *authTitle = new QLabel("Вход в аккаунт AtomVPN", authCard);
    authTitle->setStyleSheet("font-size: 20px; font-weight: 800;");
    auto *authSub = new QLabel("Подписки с сайта и Telegram-бота синхронизируются автоматически", authCard);
    authSub->setWordWrap(true);
    authSub->setObjectName("atomMuted");
    auto *loginEdit = new QLineEdit(authCard);
    loginEdit->setPlaceholderText("Логин или Email");
    auto *passEdit = new QLineEdit(authCard);
    passEdit->setPlaceholderText("Пароль");
    passEdit->setEchoMode(QLineEdit::Password);
    auto *rememberChk = new QCheckBox("Запомнить меня на этом устройстве", authCard);
    rememberChk->setChecked(true);
    auto *authErr = new QLabel(authCard);
    authErr->setStyleSheet("color: #DC2626; font-weight: 600;");
    authErr->hide();

    auto *authBtnRow = new QHBoxLayout();
    auto *doLoginBtn = new QPushButton("Войти", authCard);
    doLoginBtn->setObjectName("atomPrimaryBtn");
    auto *doRegBtn = new QPushButton("Создать аккаунт на сайте", authCard);
    authBtnRow->addWidget(doLoginBtn);
    authBtnRow->addWidget(doRegBtn);

    ac->addWidget(authTitle);
    ac->addWidget(authSub);
    ac->addWidget(loginEdit);
    ac->addWidget(passEdit);
    ac->addWidget(rememberChk);
    ac->addWidget(authErr);
    ac->addLayout(authBtnRow);
    authWrap->addWidget(authCard, 0, Qt::AlignHCenter);
    authWrap->addStretch();
    profStack->addWidget(authBox);

    // Profile subpage 1: Full Logged-in Profile (without Tasks/Gifts)
    auto *accScroll = new QScrollArea(profStack);
    accScroll->setWidgetResizable(true);
    auto *accBox = new QWidget(accScroll);
    accBox->setStyleSheet("background: transparent;");
    auto *accLay = new QVBoxLayout(accBox);
    accLay->setContentsMargins(0, 0, 8, 0);
    accLay->setSpacing(14);

    // 1) Header: Avatar + Login/Email + Sync
    auto *hdrCard = new QFrame(accBox);
    hdrCard->setObjectName("atomCard");
    auto *hdrRow = new QHBoxLayout(hdrCard);
    hdrRow->setContentsMargins(20, 16, 20, 16);
    hdrRow->setSpacing(14);
    auto *avatarLbl = new QLabel("A", hdrCard);
    avatarLbl->setFixedSize(48, 48);
    avatarLbl->setAlignment(Qt::AlignCenter);
    avatarLbl->setStyleSheet("background-color: #1E40AF; color: #FFFFFF; border-radius: 24px; font-size: 20px; font-weight: 800;");
    auto *userCol = new QVBoxLayout();
    auto *accLoginLbl = new QLabel("Пользователь", hdrCard);
    accLoginLbl->setStyleSheet("font-size: 18px; font-weight: 800; color: #0F172A;");
    auto *accEmailLbl = new QLabel("user@atomvpn", hdrCard);
    accEmailLbl->setObjectName("atomMuted");
    userCol->addWidget(accLoginLbl);
    userCol->addWidget(accEmailLbl);
    auto *syncSubBtn = new QPushButton("Синхронизировать", hdrCard);
    hdrRow->addWidget(avatarLbl);
    hdrRow->addLayout(userCol, 1);
    hdrRow->addWidget(syncSubBtn);
    accLay->addWidget(hdrCard);

    // 2) Tariff Bento Card
    auto *tarCard = new QFrame(accBox);
    tarCard->setObjectName("atomCard");
    auto *acl = new QVBoxLayout(tarCard);
    acl->setContentsMargins(22, 18, 22, 18);
    acl->setSpacing(10);
    auto *tarTop = new QHBoxLayout();
    auto *accTariffBadge = new QLabel("СТАРТ", tarCard);
    accTariffBadge->setStyleSheet("font-size: 22px; font-weight: 800; color: #1E40AF;");
    auto *accExpLbl = new QLabel("Активен до: —", tarCard);
    accExpLbl->setStyleSheet("font-size: 14px; font-weight: 600; color: #475569;");
    tarTop->addWidget(accTariffBadge);
    tarTop->addStretch();
    tarTop->addWidget(accExpLbl);
    auto *profTrBar = new QProgressBar(tarCard);
    profTrBar->setRange(0, 100);
    profTrBar->setValue(0);
    profTrBar->setTextVisible(false);
    auto *profTrLbl = new QLabel("0.0 из 5.0 ГБ в месяц • Без ограничений скорости", tarCard);
    profTrLbl->setObjectName("atomMuted");
    auto *accBtns = new QHBoxLayout();
    auto *buySiteBtn = new QPushButton("Продлить", tarCard);
    buySiteBtn->setObjectName("atomPrimaryBtn");
    auto *changeTariffBtn = new QPushButton("Сменить тариф", tarCard);
    accBtns->addWidget(buySiteBtn, 1);
    accBtns->addWidget(changeTariffBtn, 1);
    acl->addLayout(tarTop);
    acl->addWidget(profTrBar);
    acl->addWidget(profTrLbl);
    acl->addLayout(accBtns);
    accLay->addWidget(tarCard);

    // 3) Money Card
    auto *moneyTitle = new QLabel("Деньги", accBox);
    moneyTitle->setObjectName("atomMuted");
    accLay->addWidget(moneyTitle);
    auto *moneyCard = new QFrame(accBox);
    moneyCard->setObjectName("atomCard");
    auto *ml = new QVBoxLayout(moneyCard);
    ml->setContentsMargins(20, 14, 20, 14);
    ml->setSpacing(10);
    auto *balRow = new QHBoxLayout();
    auto *balTxt = new QLabel("Баланс", moneyCard);
    balTxt->setStyleSheet("font-size: 14px; font-weight: 600; color: #0F172A;");
    auto *balVal = new QLabel("0 ₽", moneyCard);
    balVal->setStyleSheet("font-size: 16px; font-weight: 800; color: #0F172A;");
    auto *topupBtn = new QPushButton("Пополнить", moneyCard);
    topupBtn->setObjectName("atomPrimaryBtn");
    balRow->addWidget(balTxt);
    balRow->addStretch();
    balRow->addWidget(balVal);
    balRow->addSpacing(10);
    balRow->addWidget(topupBtn);
    auto *autoRenewChk = new QCheckBox("Автопродление подписки с баланса", moneyCard);
    auto *promoBtn = new QPushButton("Ввести промокод  ›", moneyCard);
    promoBtn->setStyleSheet("border: none; text-align: left; padding: 6px 0; background: transparent; color: #0F172A;");
    ml->addLayout(balRow);
    ml->addWidget(autoRenewChk);
    ml->addWidget(promoBtn);
    accLay->addWidget(moneyCard);

    // 4) Account Card (Devices, Traffic, VPN Settings, Invite, Support)
    auto *accSecTitle = new QLabel("Аккаунт", accBox);
    accSecTitle->setObjectName("atomMuted");
    accLay->addWidget(accSecTitle);
    auto *accMenuCard = new QFrame(accBox);
    accMenuCard->setObjectName("atomCard");
    auto *aml = new QVBoxLayout(accMenuCard);
    aml->setContentsMargins(20, 12, 20, 12);
    aml->setSpacing(6);
    auto makeRowBtn = [accMenuCard](const QString &t) {
        auto *b = new QPushButton(t, accMenuCard);
        b->setStyleSheet("border: none; text-align: left; padding: 9px 4px; background: transparent; font-size: 14px; font-weight: 600; color: #0F172A;");
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };
    auto *devBtn = makeRowBtn("Устройства и входы (подписка)  ›");
    auto *profVpnSetBtn = makeRowBtn("Настройки VPN  ›");
    auto *inviteBtn = makeRowBtn("Позвать друга (копировать ссылку)  ›");
    auto *profSupBtn = makeRowBtn("Написать в поддержку  ›");
    aml->addWidget(devBtn);
    aml->addWidget(profVpnSetBtn);
    aml->addWidget(inviteBtn);
    aml->addWidget(profSupBtn);
    accLay->addWidget(accMenuCard);

    auto *logoutBtn = new QPushButton("Выйти из аккаунта", accBox);
    logoutBtn->setStyleSheet("background: transparent; border: 1px solid #FECACA; color: #DC2626; font-weight: 700; border-radius: 12px; padding: 10px;");
    accLay->addWidget(logoutBtn);
    accLay->addStretch();
    accScroll->setWidget(accBox);
    profStack->addWidget(accScroll);
    pages->addWidget(pageProfile);

    // === HELPERS & STATE BINDINGS ===
    const QList<QPushButton *> navBtns = {navHome, navServers, navSupport, navHelp, navSettings, navProfile};
    auto switchPage = [pages, navBtns](int idx) {
        pages->setCurrentIndex(idx);
        for (int i = 0; i < navBtns.size(); ++i) {
            navBtns[i]->setProperty("active", i == idx);
            repolishWidget(navBtns[i]);
        }
    };

    // Always stay in AtomVPN UI (Throne menu hidden)
    rootStack->setCurrentIndex(0);
    if (window->menuBar()) window->menuBar()->setVisible(false);
    for (auto *tb : throneToolBars) {
        if (tb) tb->setVisible(false);
    }
    if (btnTesting) btnTesting->setVisible(false);
    if (btnRouting) btnRouting->setVisible(false);
    if (btnTools) btnTools->setVisible(false);

    auto refreshProfileUi = [session, profStack, avatarLbl, accLoginLbl, accEmailLbl, accTariffBadge, accExpLbl, profTrBar, profTrLbl, navProfile, trVal, trBar] {
        const bool logged = !session->token.isEmpty();
        profStack->setCurrentIndex(logged ? 1 : 0);
        if (logged) {
            const QString dispName = !session->name.isEmpty() ? session->name
                                   : (session->login.isEmpty() ? session->email : session->login);
            avatarLbl->setText(dispName.isEmpty() ? "A" : dispName.left(1).toUpper());
            accLoginLbl->setText(session->accountId.isEmpty() ? dispName : QString("%1  •  ID: %2").arg(dispName, session->accountId));
            accEmailLbl->setText(session->email);
            accTariffBadge->setText(session->tariff.toUpper());
            accExpLbl->setText("Активен до: " + (session->expiresAt.isEmpty() ? "—" : session->expiresAt));
            navProfile->setText("Профиль");
            const QString trText = QString("%1 из %2 ГБ").arg(session->usedGb, 0, 'f', 1).arg(session->totalGb, 0, 'f', 1);
            trVal->setText(trText);
            profTrLbl->setText(trText + " в месяц • Подписка активна");
            const int pct = session->totalGb > 0 ? qBound(0, int((session->usedGb / session->totalGb) * 100.0), 100) : 0;
            trBar->setValue(pct);
            profTrBar->setValue(pct);
        } else {
            navProfile->setText("Войти в аккаунт");
            trVal->setText("0.0 из 5.0 ГБ");
            trBar->setValue(0);
        }
    };
    refreshProfileUi();

    auto *rebuildPtr = new std::function<void()>();
    *rebuildPtr = [srvGrid, srvGridHost, srvSearch, selectedProfileId, mw, srvNameLbl, srvProtoLbl, srvPingLbl, dlVal, switchPage, rebuildPtr]() -> void {
        while (QLayoutItem *it = srvGrid->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        if (!Configs::dataManager || !Configs::dataManager->profilesRepo) return;
        const QString filter = srvSearch->text().trimmed().toLower();
        const auto ids = Configs::dataManager->profilesRepo->GetAllProfileIds();
        if (*selectedProfileId < 0 && !ids.isEmpty()) {
            *selectedProfileId = ids.first();
        }
        int col = 0, row = 0;
        for (int id : ids) {
            auto p = Configs::dataManager->profilesRepo->GetProfile(id);
            if (!p) continue;
            if (!filter.isEmpty() && !p->name.toLower().contains(filter)) continue;
            const bool isSel = (id == *selectedProfileId);
            if (isSel) {
                srvNameLbl->setText(p->name);
                srvProtoLbl->setText((p->type.isEmpty() ? "VLESS" : p->type.toUpper()) + " • AtomVPN");
                const QString pingTxt = p->latency > 0 ? QString("%1 мс").arg(p->latency) : "— мс";
                srvPingLbl->setText(pingTxt);
                dlVal->setText(pingTxt);
            }

            auto *card = new QFrame(srvGridHost);
            card->setObjectName("atomServerCard");
            card->setProperty("active", isSel);
            auto *cl = new QVBoxLayout(card);
            cl->setContentsMargins(16, 14, 16, 14);
            cl->setSpacing(6);

            auto *nm = new QLabel(p->name, card);
            nm->setStyleSheet("font-size: 14px; font-weight: 700; color: #0F172A;");
            nm->setWordWrap(true);
            auto *meta = new QLabel(QString("%1 • %2")
                .arg(p->type.toUpper(), p->latency > 0 ? QString("%1 мс").arg(p->latency) : "готов"), card);
            meta->setObjectName("atomMuted");
            auto *btn = new QPushButton(isSel ? "Выбран ✓" : "Выбрать", card);
            if (isSel) btn->setObjectName("atomPrimaryBtn");

            QObject::connect(btn, &QPushButton::clicked, card, [id, selectedProfileId, mw, switchPage, rebuildPtr] {
                *selectedProfileId = id;
                if (mw) mw->profile_start(id);
                (*rebuildPtr)();
                switchPage(0);
            });

            cl->addWidget(nm);
            cl->addWidget(meta);
            cl->addWidget(btn);
            srvGrid->addWidget(card, row, col);
            col = (col + 1) % 3;
            if (col == 0) ++row;
        }
        if (ids.isEmpty()) {
            auto *empty = new QLabel("Серверы появятся после входа и синхронизации подписки.", srvGridHost);
            empty->setObjectName("atomMuted");
            srvGrid->addWidget(empty, 0, 0);
        }
    };
    auto rebuildServerCards = [rebuildPtr] { (*rebuildPtr)(); };
    rebuildServerCards();

    auto syncFromServer = [window, nam, session, refreshProfileUi, rebuildServerCards, switchPage](bool interactive) {
        if (session->token.isEmpty()) return;
        auto *reply = nam->get(makeApiRequest("/api/sub/me", session->token));
        QObject::connect(reply, &QNetworkReply::finished, window, [window, reply, session, refreshProfileUi, rebuildServerCards, switchPage, interactive] {
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            if (code != 200) {
                if (code == 401) {
                    ClearSession();
                    session->token.clear();
                    refreshProfileUi();
                    switchPage(5);
                }
                if (interactive) QMessageBox::warning(window, "AtomVPN", "Не удалось синхронизировать аккаунт.");
                return;
            }
            const auto u = QJsonDocument::fromJson(raw).object().value("user").toObject();
            session->accountId = u.value("id").toString(session->accountId);
            session->name = u.value("name").toString(session->name);
            session->tariff = u.value("tariff").toString(session->tariff);
            session->expiresAt = u.value("expires_at").toString(session->expiresAt);
            session->subUrl = u.value("sub_url").toString(session->subUrl);
            session->usedGb = u.value("traffic_used_gb").toDouble(session->usedGb);
            session->totalGb = u.value("traffic_total_gb").toDouble(session->totalGb);
            SaveSession(*session);
            refreshProfileUi();
            upsertAtomSubscriptionGroup(session->subUrl);
            QTimer::singleShot(1200, window, [rebuildServerCards] { rebuildServerCards(); });
            if (interactive) {
                QMessageBox::information(window, "AtomVPN", "Подписка синхронизирована: " + session->tariff);
            }
        });
    };

    // Navigation clicks
    QObject::connect(navHome, &QPushButton::clicked, window, [switchPage] { switchPage(0); });
    QObject::connect(navServers, &QPushButton::clicked, window, [switchPage, rebuildServerCards] {
        rebuildServerCards();
        switchPage(1);
    });
    QObject::connect(navSupport, &QPushButton::clicked, window, [switchPage] { switchPage(2); });
    QObject::connect(navHelp, &QPushButton::clicked, window, [switchPage] { switchPage(3); });
    QObject::connect(navSettings, &QPushButton::clicked, window, [switchPage] { switchPage(4); });
    QObject::connect(navProfile, &QPushButton::clicked, window, [switchPage] { switchPage(5); });
    QObject::connect(srvChangeBtn, &QPushButton::clicked, window, [switchPage, rebuildServerCards] {
        rebuildServerCards();
        switchPage(1);
    });
    QObject::connect(profVpnSetBtn, &QPushButton::clicked, window, [switchPage] { switchPage(4); });
    QObject::connect(profSupBtn, &QPushButton::clicked, window, [switchPage] { switchPage(2); });
    QObject::connect(inviteBtn, &QPushButton::clicked, window, [window, session] {
        const QString ref = QString("%1/?ref=%2").arg(kSiteBase, session->login.isEmpty() ? "atom" : session->login);
        QGuiApplication::clipboard()->setText(ref);
        QMessageBox::information(window, "AtomVPN", "Реферальная ссылка скопирована:\n" + ref);
    });
    QObject::connect(changeTariffBtn, &QPushButton::clicked, window, [] { QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSiteBase))); });
    QObject::connect(topupBtn, &QPushButton::clicked, window, [] { QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSiteBase))); });
    QObject::connect(promoBtn, &QPushButton::clicked, window, [window] {
        QMessageBox::information(window, "AtomVPN", "Активировать промокод можно в личном кабинете на сайте или в Telegram-боте AtomVPN.");
    });
    QObject::connect(devBtn, &QPushButton::clicked, window, [window, session] {
        QDialog dlg(window);
        dlg.setWindowTitle("Устройства и входы — AtomVPN");
        dlg.resize(780, 540);
        dlg.setMinimumSize(680, 460);
        dlg.setStyleSheet("QDialog { background-color: #EEF2F7; color: #0F172A; }");
        auto *lay = new QVBoxLayout(&dlg);
        lay->setContentsMargins(20, 20, 20, 20);
        lay->setSpacing(12);
        auto *hdr = new QLabel("Устройства и входы с активной подпиской", &dlg);
        hdr->setStyleSheet("font-size: 16px; font-weight: 800; color: #0F172A;");
        lay->addWidget(hdr);

        QSettings st("AtomVPN", "ThroneClient");
        if (!st.contains("devices_json")) {
            QJsonArray init;
            QJsonObject cur;
            cur["id"] = "dev_this_pc";
            cur["name"] = QSysInfo::machineHostName() + " (этот ПК)";
            cur["os"] = QSysInfo::prettyProductName();
            cur["last"] = QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm");
            cur["active"] = true;
            init.append(cur);
            st.setValue("devices_json", QString::fromUtf8(QJsonDocument(init).toJson(QJsonDocument::Compact)));
        }

        auto *scroll = new QScrollArea(&dlg);
        scroll->setWidgetResizable(true);
        scroll->setStyleSheet("QScrollArea { background-color: #EEF2F7; border: none; }");
        auto *host = new QWidget(scroll);
        host->setStyleSheet("background-color: #EEF2F7;");
        auto *listLay = new QVBoxLayout(host);
        listLay->setSpacing(8);
        scroll->setWidget(host);
        lay->addWidget(scroll, 1);

        auto *renderPtr = new std::function<void()>();
        *renderPtr = [host, listLay, session, renderPtr]() {
            while (QLayoutItem *it = listLay->takeAt(0)) {
                if (it->widget()) it->widget()->deleteLater();
                delete it;
            }
            QSettings s("AtomVPN", "ThroneClient");
            QJsonArray arr = QJsonDocument::fromJson(s.value("devices_json").toString().toUtf8()).array();
            for (int i = 0; i < arr.size(); ++i) {
                QJsonObject obj = arr[i].toObject();
                const bool active = obj.value("active").toBool(true);
                auto *card = new QFrame(host);
                card->setObjectName("atomCard");
                auto *row = new QHBoxLayout(card);
                row->setContentsMargins(14, 12, 14, 12);
                auto *col = new QVBoxLayout();
                auto *nm = new QLabel(obj.value("name").toString() + (active ? "" : " (отключено)"), card);
                nm->setStyleSheet(QString("font-weight: 700; color: %1;").arg(active ? "#0F172A" : "#94A3B8"));
                auto *meta = new QLabel(QString("%1 • Тариф: %2 • Вход: %3")
                    .arg(obj.value("os").toString(), session->tariff, obj.value("last").toString()), card);
                meta->setObjectName("atomMuted");
                col->addWidget(nm);
                col->addWidget(meta);
                auto *actBtn = new QPushButton(active ? "Удалить" : "Вернуть", card);
                actBtn->setMinimumWidth(115);
                actBtn->setStyleSheet(active
                    ? "color: #DC2626; border: 1px solid #FECACA; background: #FEF2F2; font-weight: 700;"
                    : "color: #1E40AF; border: 1px solid #BFDBFE; background: #EFF6FF; font-weight: 700;");
                QObject::connect(actBtn, &QPushButton::clicked, card, [i, active, renderPtr] {
                    QSettings s2("AtomVPN", "ThroneClient");
                    QJsonArray a2 = QJsonDocument::fromJson(s2.value("devices_json").toString().toUtf8()).array();
                    if (i >= 0 && i < a2.size()) {
                        QJsonObject o = a2[i].toObject();
                        o["active"] = !active;
                        a2[i] = o;
                        s2.setValue("devices_json", QString::fromUtf8(QJsonDocument(a2).toJson(QJsonDocument::Compact)));
                    }
                    (*renderPtr)();
                });
                row->addLayout(col, 1);
                row->addWidget(actBtn);
                listLay->addWidget(card);
            }
            listLay->addStretch();
        };
        (*renderPtr)();

        auto *closeBtn = new QPushButton("Закрыть", &dlg);
        closeBtn->setObjectName("atomPrimaryBtn");
        QObject::connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
        lay->addWidget(closeBtn, 0, Qt::AlignRight);
        dlg.exec();
    });
    QObject::connect(srvSearch, &QLineEdit::textChanged, window, [rebuildServerCards] { rebuildServerCards(); });
    QObject::connect(refreshSrvBtn, &QPushButton::clicked, window, [syncFromServer, rebuildServerCards] {
        syncFromServer(true);
        rebuildServerCards();
    });
    QObject::connect(autoPickBtn, &QPushButton::clicked, window, [mw, selectedProfileId, rebuildServerCards, switchPage] {
        if (!Configs::dataManager || !Configs::dataManager->profilesRepo) return;
        int bestId = -1, bestLat = 999999;
        for (int id : Configs::dataManager->profilesRepo->GetAllProfileIds()) {
            auto p = Configs::dataManager->profilesRepo->GetProfile(id);
            if (!p) continue;
            if (bestId < 0 || (p->latency > 0 && p->latency < bestLat)) {
                bestId = id;
                if (p->latency > 0) bestLat = p->latency;
            }
        }
        if (bestId >= 0 && mw) {
            *selectedProfileId = bestId;
            mw->profile_start(bestId);
            rebuildServerCards();
            switchPage(0);
        }
    });

    QObject::connect(splitAppsBtn, &QPushButton::clicked, window, [window] {
        QDialog dlg(window);
        dlg.setWindowTitle("Приложения в обход VPN — AtomVPN");
        dlg.resize(620, 440);
        dlg.setStyleSheet("QDialog { background-color: #EEF2F7; color: #0F172A; }");
        auto *lay = new QVBoxLayout(&dlg);
        lay->setContentsMargins(20, 20, 20, 20);
        lay->setSpacing(12);
        auto *lbl = new QLabel("Укажите имена процессов (.exe), которые должны работать напрямую без VPN (по одному на строке):", &dlg);
        lbl->setWordWrap(true);
        auto *edit = new QTextEdit(&dlg);
        QSettings st("AtomVPN", "ThroneClient");
        edit->setPlainText(st.value("bypassApps", "steam.exe\ndiscord.exe\ntelegram.exe").toString());
        auto *btnRow = new QHBoxLayout();
        auto *saveBtn = new QPushButton("Сохранить", &dlg);
        saveBtn->setObjectName("atomPrimaryBtn");
        auto *cancelBtn = new QPushButton("Отмена", &dlg);
        btnRow->addStretch();
        btnRow->addWidget(cancelBtn);
        btnRow->addWidget(saveBtn);
        lay->addWidget(lbl);
        lay->addWidget(edit, 1);
        lay->addLayout(btnRow);
        QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
        QObject::connect(saveBtn, &QPushButton::clicked, &dlg, [&dlg, edit] {
            QSettings("AtomVPN", "ThroneClient").setValue("bypassApps", edit->toPlainText().trimmed());
            dlg.accept();
        });
        dlg.exec();
    });

    // Main Power Button & Animated Atom Orb
    auto togglePower = [window, mw, session, selectedProfileId, switchPage, syncFromServer] {
        if (!mw) return;
        if (mw->runningSnapshot()) {
            mw->profile_stop();
            return;
        }
        int id = *selectedProfileId;
        if (id < 0 && Configs::dataManager && Configs::dataManager->profilesRepo) {
            const auto ids = Configs::dataManager->profilesRepo->GetAllProfileIds();
            if (!ids.isEmpty()) id = ids.first();
        }
        if (id < 0) {
            if (session->token.isEmpty()) {
                switchPage(5);
            } else {
                syncFromServer(true);
                switchPage(1);
            }
            return;
        }
        *selectedProfileId = id;
        mw->profile_start(id);
    };
    powerOrb->onClicked = togglePower;
    QObject::connect(powerBtn, &QPushButton::clicked, window, togglePower);

    // Settings toggles -> Throne engine
    QObject::connect(chkSysProxy, &QCheckBox::toggled, window, [mw](bool on) {
        if (!mw) return;
        if (auto *act = mw->findChild<QAction *>("menu_spmode_system_proxy")) {
            act->setChecked(on);
            emit act->triggered(on);
        }
    });
    QObject::connect(chkTun, &QCheckBox::toggled, window, [mw](bool on) {
        if (!mw) return;
        if (auto *act = mw->findChild<QAction *>("menu_spmode_vpn")) {
            act->setChecked(on);
            emit act->triggered(on);
        }
    });

    // AI Support send
    auto sendAi = [nam, supInput, supChat, supSend] {
        const QString text = supInput->text().trimmed();
        if (text.isEmpty()) return;
        supInput->clear();
        supChat->append(QString("<p><b>Вы:</b> %1</p>").arg(text.toHtmlEscaped()));
        supSend->setEnabled(false);

        QJsonObject body;
        body["message"] = text;
        auto *reply = nam->post(makeApiRequest("/api/ai"), QJsonDocument(body).toJson());
        QObject::connect(reply, &QNetworkReply::finished, supChat, [nam, text, reply, supChat, supSend] {
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            const auto obj = QJsonDocument::fromJson(raw).object();
            const QString ans = obj.value("reply").toString(obj.value("answer").toString());
            const bool filtered = obj.value("filtered").toBool(false);
            const QString model = obj.value("model").toString();

            const QString gkey = obj.value("gemini_key").toString();
            if (code == 200 && !filtered && model == "local-fallback" && !gkey.isEmpty()) {
                QNetworkRequest greq(QUrl("https://generativelanguage.googleapis.com/v1beta/models/gemini-3.5-flash:generateContent?key=" + gkey));
                greq.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
                QJsonObject sysPart;
                sysPart["text"] = "Ты — официальный ИИ-помощник службы поддержки AtomVPN. Отвечай ТОЛЬКО на русском, кратко (2-5 предложений) и ТОЛЬКО по вопросам AtomVPN и VPN (тарифы Старт/Базовый/Максимум, установка Windows/Android/iPhone/incy/Happ/Linux, подписка, раздельное туннелирование, оплата). На любые посторонние темы — вежливо отказывай.";
                QJsonObject sysInst; sysInst["parts"] = QJsonArray{sysPart};
                QJsonObject usrPart; usrPart["text"] = text.left(800);
                QJsonObject usrMsg; usrMsg["role"] = "user"; usrMsg["parts"] = QJsonArray{usrPart};
                QJsonObject genCfg; genCfg["maxOutputTokens"] = 1024; genCfg["temperature"] = 0.35;
                QJsonObject gbody; gbody["systemInstruction"] = sysInst; gbody["contents"] = QJsonArray{usrMsg}; gbody["generationConfig"] = genCfg;

                auto *greply = nam->post(greq, QJsonDocument(gbody).toJson());
                QObject::connect(greply, &QNetworkReply::finished, supChat, [greply, supChat, supSend, ans] {
                    supSend->setEnabled(true);
                    const auto gobj = QJsonDocument::fromJson(greply->readAll()).object();
                    greply->deleteLater();
                    const QString gtxt = gobj.value("candidates").toArray().first().toObject()
                        .value("content").toObject().value("parts").toArray().first().toObject().value("text").toString().trimmed();
                    const QString finalAns = gtxt.isEmpty() ? ans : gtxt;
                    supChat->append(QString("<p><b>AtomVPN ИИ:</b> %1</p>").arg(finalAns.toHtmlEscaped()));
                });
                return;
            }

            supSend->setEnabled(true);
            if (code == 200 && !ans.isEmpty()) {
                supChat->append(QString("<p><b>AtomVPN ИИ:</b> %1</p>").arg(ans.toHtmlEscaped()));
            } else {
                supChat->append("<p><b>AtomVPN ИИ:</b> Сервер поддержки временно недоступен.</p>");
            }
        });
    };
    QObject::connect(supSend, &QPushButton::clicked, window, sendAi);
    QObject::connect(supInput, &QLineEdit::returnPressed, window, sendAi);
    new QShortcut(QKeySequence(Qt::Key_Return), supInput, sendAi, Qt::WidgetShortcut);
    new QShortcut(QKeySequence(Qt::Key_Enter), supInput, sendAi, Qt::WidgetShortcut);

    // Auth handlers
    auto submitAuth = [nam, session, loginEdit, passEdit, rememberChk, authErr, refreshProfileUi, syncFromServer, switchPage]() {
        const QString login = loginEdit->text().trimmed();
        const QString pass = passEdit->text();
        if (login.isEmpty() || pass.isEmpty()) {
            authErr->setText("Введите логин/email и пароль.");
            authErr->show();
            return;
        }
        authErr->hide();
        QJsonObject body;
        body["identifier"] = login;
        body["password"] = pass;
        auto *reply = nam->post(makeApiRequest("/api/auth/login"), QJsonDocument(body).toJson());
        QObject::connect(reply, &QNetworkReply::finished, authErr, [reply, session, passEdit, rememberChk, authErr, refreshProfileUi, syncFromServer, switchPage] {
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString networkError = reply->errorString();
            reply->deleteLater();
            passEdit->clear();
            const auto obj = QJsonDocument::fromJson(raw).object();
            if (code < 200 || code >= 300 || obj.value("token").toString().isEmpty()) {
                authErr->setText(obj.value("error").toString(code == 0 ? networkError : "Ошибка авторизации. Проверьте данные."));
                authErr->show();
                return;
            }
            const auto u = obj.value("user").toObject();
            session->token = obj.value("token").toString();
            session->accountId = u.value("id").toString();
            session->name = u.value("name").toString();
            session->login = u.value("login").toString();
            session->email = u.value("email").toString();
            session->tariff = u.value("tariff").toString("Старт");
            session->expiresAt = u.value("expires_at").toString();
            session->subUrl = u.value("sub_url").toString();
            session->usedGb = u.value("traffic_used_gb").toDouble(0.0);
            session->totalGb = u.value("traffic_total_gb").toDouble(5.0);
            session->remember = rememberChk->isChecked();
            SaveSession(*session);
            refreshProfileUi();
            syncFromServer(false);
            switchPage(0);
        });
    };
    QObject::connect(doLoginBtn, &QPushButton::clicked, window, submitAuth);
    QObject::connect(doRegBtn, &QPushButton::clicked, window, [] {
        QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSiteBase) + "/#/profile"));
    });
    QObject::connect(syncSubBtn, &QPushButton::clicked, window, [syncFromServer] { syncFromServer(true); });
    QObject::connect(buySiteBtn, &QPushButton::clicked, window, [] { QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSiteBase))); });
    QObject::connect(logoutBtn, &QPushButton::clicked, window, [session, refreshProfileUi] {
        ClearSession();
        session->token.clear();
        refreshProfileUi();
    });

    // Live 1s connection & timer poll
    auto *liveTimer = new QTimer(window);
    QObject::connect(liveTimer, &QTimer::timeout, window, [mw, powerOrb, powerBtn, statusTitle, statusSub, sideDot, tmVal, connectedSinceMs, srvNameLbl] {
        const auto runProf = mw ? mw->runningSnapshot() : nullptr;
        const bool isConn = (runProf != nullptr);
        powerOrb->setConnected(isConn);
        if (isConn) {
            if (*connectedSinceMs == 0) *connectedSinceMs = QDateTime::currentMSecsSinceEpoch();
            const qint64 secs = qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - *connectedSinceMs) / 1000);
            const QString hhmmss = QString("%1:%2:%3")
                .arg(secs / 3600, 2, 10, QChar('0'))
                .arg((secs % 3600) / 60, 2, 10, QChar('0'))
                .arg(secs % 60, 2, 10, QChar('0'));
            statusTitle->setText("ПОДКЛЮЧЁН");
            statusSub->setText("Работаю • " + runProf->name);
            powerBtn->setText("Отключить VPN");
            powerBtn->setStyleSheet("background-color: #16A34A; color: #FFFFFF; border: none; border-radius: 14px; font-weight: 700;");
            sideDot->setStyleSheet("color: #16A34A; font-size: 13px;");
            tmVal->setText(hhmmss);
            srvNameLbl->setText(runProf->name);
        } else {
            *connectedSinceMs = 0;
            statusTitle->setText("ОТКЛЮЧЁН");
            statusSub->setText("Нажмите на атом или кнопку ниже для подключения");
            powerBtn->setText("Подключить VPN");
            powerBtn->setStyleSheet("");
            sideDot->setStyleSheet("color: #94A3B8; font-size: 13px;");
            tmVal->setText("00:00:00");
        }
    });
    liveTimer->start(1000);

    // Initial landing page: Home if logged in, Profile/Auth if not
    switchPage(session->token.isEmpty() ? 5 : 0);
    if (!session->token.isEmpty()) {
        QTimer::singleShot(500, window, [syncFromServer] { syncFromServer(false); });
    }
}

} // namespace AtomVpn
