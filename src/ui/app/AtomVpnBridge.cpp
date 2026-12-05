#include "include/ui/app/AtomVpnBridge.hpp"

#include <QCheckBox>
#include <QDate>
#include <QDateTime>
#include <QDesktopServices>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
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
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSslConfiguration>
#include <QStackedWidget>
#include <QStyle>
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

static const char *kSiteBase = "https://45-148-116-106.sslip.io:8080";

static QNetworkRequest makeApiRequest(const QString &path, const QString &bearer = {}) {
    QNetworkRequest req(QUrl(QString::fromLatin1(kSiteBase) + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    if (!bearer.isEmpty()) {
        req.setRawHeader("Authorization", ("Bearer " + bearer).toUtf8());
    }
    QSslConfiguration ssl = req.sslConfiguration();
    ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
    req.setSslConfiguration(ssl);
    return req;
}

UserSession LoadSession() {
    QSettings st("AtomVPN", "ThroneClient");
    UserSession s;
    s.remember = st.value("remember", true).toBool();
    s.advancedMode = st.value("advancedMode", false).toBool();
    if (s.remember) {
        s.token = st.value("token").toString();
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
    window->setWindowTitle("AtomVPN");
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
        QPushButton#atomNavBtn {
            background-color: transparent; color: #475569; border: none;
            border-radius: 12px; padding: 8px 14px; text-align: center; font-size: 13px; font-weight: 600;
        }
        QPushButton#atomNavBtn:hover { background-color: #F1F5F9; color: #0F172A; }
        QPushButton#atomNavBtn[active="true"] {
            background-color: #E0E7FF; color: #1E40AF; font-weight: 700;
        }
        QPushButton {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;
            border-radius: 12px; padding: 9px 16px; font-weight: 600;
        }
        QPushButton:hover { background-color: #E0E7FF; color: #1E40AF; border-color: #93C5FD; }
        QPushButton#atomPrimaryBtn {
            background-color: #1E40AF; color: #FFFFFF; border: none; font-weight: 700; border-radius: 14px;
        }
        QPushButton#atomPrimaryBtn:hover { background-color: #1D4ED8; }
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
        QScrollArea { border: none; background: transparent; }
        QLabel#atomH1 { font-size: 26px; font-weight: 800; color: #0F172A; }
        QLabel#atomMuted { color: #64748B; font-size: 13px; }
        QLabel#atomBadge {
            background-color: #E0E7FF; color: #1E40AF; border-radius: 10px;
            padding: 3px 10px; font-size: 12px; font-weight: 700;
        }
    )");
}

static void upsertAtomSubscriptionGroup(const QString &subUrl) {
    if (subUrl.isEmpty() || !Configs::dataManager || !Configs::dataManager->groupsRepo) return;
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
            m_phase += m_connected ? 0.065 : 0.025;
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
        const QColor accent = m_connected ? QColor("#16A34A") : QColor("#1E40AF");
        const QColor glow = m_connected ? QColor(22, 163, 74, m_hover ? 52 : 34)
                                        : QColor(30, 64, 175, m_hover ? 48 : 28);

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

    // Preserve original Throne UI in rootStack page 1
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

    // Floating return bar when user switches to full Throne mode
    auto *returnBar = new QToolBar("AtomVPN Mode", window);
    returnBar->setMovable(false);
    auto *backToAtomBtn = new QPushButton("← Вернуться в интерфейс AtomVPN", returnBar);
    backToAtomBtn->setObjectName("atomPrimaryBtn");
    returnBar->addWidget(backToAtomBtn);
    window->addToolBar(Qt::TopToolBarArea, returnBar);

    // Outer shell layout: Top Pages + Bottom Horizontal Dock
    auto *shellLay = new QVBoxLayout(atomShell);
    shellLay->setContentsMargins(20, 16, 20, 16);
    shellLay->setSpacing(14);

    // === CONTENT STACK ===
    auto *pages = new QStackedWidget(atomShell);
    pages->setObjectName("atomContent");
    shellLay->addWidget(pages, 1);

    // === BOTTOM HORIZONTAL DOCK ===
    auto *sidebar = new QFrame(atomShell);
    sidebar->setObjectName("atomSidebar");
    sidebar->setFixedHeight(66);
    auto *sideLay = new QHBoxLayout(sidebar);
    sideLay->setContentsMargins(16, 8, 16, 8);
    sideLay->setSpacing(6);

    auto *brandLbl = new QLabel("AtomVPN", sidebar);
    brandLbl->setStyleSheet("font-size: 18px; font-weight: 800; color: #1E40AF; letter-spacing: -0.5px;");
    auto *sideDot = new QLabel("●", sidebar);
    sideDot->setStyleSheet("color: #94A3B8; font-size: 12px;");
    sideLay->addWidget(brandLbl);
    sideLay->addWidget(sideDot);
    sideLay->addSpacing(10);

    auto makeNavBtn = [sidebar](const QString &text) {
        auto *b = new QPushButton(text, sidebar);
        b->setObjectName("atomNavBtn");
        b->setCursor(Qt::PointingHandCursor);
        return b;
    };

    auto *navHome = makeNavBtn("Главная");
    auto *navServers = makeNavBtn("Серверы");
    auto *navSupport = makeNavBtn("Поддержка ИИ");
    auto *navHelp = makeNavBtn("Помощь");
    auto *navSettings = makeNavBtn("Настройки");
    sideLay->addWidget(navHome);
    sideLay->addWidget(navServers);
    sideLay->addWidget(navSupport);
    sideLay->addWidget(navHelp);
    sideLay->addWidget(navSettings);

    sideLay->addStretch();

    auto *navThrone = makeNavBtn("Режим Throne");
    auto *navProfile = makeNavBtn("Профиль");
    sideLay->addWidget(navThrone);
    sideLay->addWidget(navProfile);

    shellLay->addWidget(sidebar);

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
        {"Как открыть расширенные настройки Throne?", "Нажмите «🛠 Режим Throne» в левом меню — откроется полный интерфейс Throne. Вернуться обратно можно одной кнопкой сверху."}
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

    auto *setCard1 = new QFrame(pageSettings);
    setCard1->setObjectName("atomCard");
    auto *sc1 = new QVBoxLayout(setCard1);
    sc1->setContentsMargins(20, 16, 20, 16);
    sc1->setSpacing(12);
    auto *sc1Title = new QLabel("Подключение", setCard1);
    sc1Title->setStyleSheet("font-size: 15px; font-weight: 700;");
    auto *chkSysProxy = new QCheckBox("Системный прокси Windows (браузеры и программы)", setCard1);
    auto *chkTun = new QCheckBox("TUN-режим (весь трафик компьютера, включая игры)", setCard1);
    if (Configs::dataManager && Configs::dataManager->settingsRepo) {
        chkSysProxy->setChecked(Configs::dataManager->settingsRepo->spmode_system_proxy);
        chkTun->setChecked(Configs::dataManager->settingsRepo->spmode_vpn);
    }
    sc1->addWidget(sc1Title);
    sc1->addWidget(chkSysProxy);
    sc1->addWidget(chkTun);
    setLay->addWidget(setCard1);

    auto *setCard2 = new QFrame(pageSettings);
    setCard2->setObjectName("atomCard");
    auto *sc2 = new QVBoxLayout(setCard2);
    sc2->setContentsMargins(20, 16, 20, 16);
    sc2->setSpacing(12);
    auto *sc2Title = new QLabel("Интерфейс", setCard2);
    sc2Title->setStyleSheet("font-size: 15px; font-weight: 700;");
    auto *openThroneBtn = new QPushButton("Открыть полный интерфейс Throne (для опытных)", setCard2);
    sc2->addWidget(sc2Title);
    sc2->addWidget(openThroneBtn);
    setLay->addWidget(setCard2);
    setLay->addStretch();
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
    auto *doRegBtn = new QPushButton("Регистрация", authCard);
    authBtnRow->addWidget(doLoginBtn);
    authBtnRow->addWidget(doRegBtn);
    auto *doGoogleBtn = new QPushButton("Войти через Google", authCard);

    ac->addWidget(authTitle);
    ac->addWidget(authSub);
    ac->addWidget(loginEdit);
    ac->addWidget(passEdit);
    ac->addWidget(rememberChk);
    ac->addWidget(authErr);
    ac->addLayout(authBtnRow);
    ac->addWidget(doGoogleBtn);
    authWrap->addWidget(authCard, 0, Qt::AlignHCenter);
    authWrap->addStretch();
    profStack->addWidget(authBox);

    // Profile subpage 1: Logged-in card
    auto *accBox = new QWidget(profStack);
    auto *accLay = new QVBoxLayout(accBox);
    accLay->setSpacing(14);
    auto *accCard = new QFrame(accBox);
    accCard->setObjectName("atomCard");
    auto *acl = new QVBoxLayout(accCard);
    acl->setContentsMargins(24, 20, 24, 20);
    acl->setSpacing(12);

    auto *accEmailLbl = new QLabel("user@atomvpn", accCard);
    accEmailLbl->setStyleSheet("font-size: 20px; font-weight: 800;");
    auto *accTariffBadge = new QLabel("Тариф: Старт", accCard);
    accTariffBadge->setObjectName("atomBadge");
    auto *accExpLbl = new QLabel("Активен до: —", accCard);
    accExpLbl->setObjectName("atomMuted");
    auto *accBtns = new QHBoxLayout();
    auto *syncSubBtn = new QPushButton("↻ Синхронизировать подписку", accCard);
    syncSubBtn->setObjectName("atomPrimaryBtn");
    auto *buySiteBtn = new QPushButton("Продлить на сайте", accCard);
    auto *logoutBtn = new QPushButton("Выйти", accCard);
    accBtns->addWidget(syncSubBtn);
    accBtns->addWidget(buySiteBtn);
    accBtns->addStretch();
    accBtns->addWidget(logoutBtn);

    acl->addWidget(accEmailLbl);
    acl->addWidget(accTariffBadge, 0, Qt::AlignLeft);
    acl->addWidget(accExpLbl);
    acl->addLayout(accBtns);
    accLay->addWidget(accCard);
    accLay->addStretch();
    profStack->addWidget(accBox);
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

    auto setShellMode = [window, rootStack, returnBar, throneToolBars, session, btnTesting, btnRouting, btnTools](bool advanced) {
        session->advancedMode = advanced;
        SaveSession(*session);
        rootStack->setCurrentIndex(advanced && rootStack->count() > 1 ? 1 : 0);
        if (window->menuBar()) window->menuBar()->setVisible(advanced);
        for (auto *tb : throneToolBars) {
            if (tb) tb->setVisible(advanced);
        }
        returnBar->setVisible(advanced);
        if (!advanced) {
            if (btnTesting) btnTesting->setVisible(false);
            if (btnRouting) btnRouting->setVisible(false);
            if (btnTools) btnTools->setVisible(false);
        }
    };
    setShellMode(session->advancedMode);

    auto refreshProfileUi = [session, profStack, accEmailLbl, accTariffBadge, accExpLbl, navProfile, trVal, trBar] {
        const bool logged = !session->token.isEmpty();
        profStack->setCurrentIndex(logged ? 1 : 0);
        if (logged) {
            accEmailLbl->setText(session->email.isEmpty() ? session->login : session->email);
            accTariffBadge->setText("Тариф: " + session->tariff);
            accExpLbl->setText("Активен до: " + (session->expiresAt.isEmpty() ? "—" : session->expiresAt));
            navProfile->setText(session->login.isEmpty() ? session->email : session->login);
            trVal->setText(QString("%1 из %2 ГБ").arg(session->usedGb, 0, 'f', 1).arg(session->totalGb, 0, 'f', 1));
            const int pct = session->totalGb > 0 ? qBound(0, int((session->usedGb / session->totalGb) * 100.0), 100) : 0;
            trBar->setValue(pct);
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

    auto syncFromServer = [window, nam, session, refreshProfileUi, rebuildServerCards](bool interactive) {
        if (session->token.isEmpty()) return;
        auto *reply = nam->get(makeApiRequest("/api/sub/me", session->token));
        QObject::connect(reply, &QNetworkReply::finished, window, [window, reply, session, refreshProfileUi, rebuildServerCards, interactive] {
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            if (code != 200) {
                if (interactive) QMessageBox::warning(window, "AtomVPN", "Не удалось синхронизировать аккаунт.");
                return;
            }
            const auto u = QJsonDocument::fromJson(raw).object().value("user").toObject();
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
    QObject::connect(navThrone, &QPushButton::clicked, window, [setShellMode] { setShellMode(true); });
    QObject::connect(openThroneBtn, &QPushButton::clicked, window, [setShellMode] { setShellMode(true); });
    QObject::connect(backToAtomBtn, &QPushButton::clicked, window, [setShellMode] { setShellMode(false); });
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

    // Main Power Button & Animated Atom Orb
    auto togglePower = [mw, selectedProfileId, switchPage] {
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
            switchPage(5);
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
        QObject::connect(reply, &QNetworkReply::finished, supChat, [reply, supChat, supSend] {
            supSend->setEnabled(true);
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            const auto obj = QJsonDocument::fromJson(raw).object();
            const QString ans = obj.value("reply").toString(obj.value("answer").toString());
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
    auto submitAuth = [nam, session, loginEdit, passEdit, rememberChk, authErr, refreshProfileUi, syncFromServer, switchPage](const QString &endpoint) {
        const QString login = loginEdit->text().trimmed();
        const QString pass = passEdit->text();
        if (endpoint != "/api/auth/google" && (login.isEmpty() || pass.isEmpty())) {
            authErr->setText("Введите логин/email и пароль.");
            authErr->show();
            return;
        }
        authErr->hide();
        QJsonObject body;
        body["login"] = login;
        body["email"] = login;
        body["password"] = pass;
        if (endpoint == "/api/auth/google") {
            body["email"] = login.isEmpty() ? QString("google_user@atomvpn.local") : login;
        }
        auto *reply = nam->post(makeApiRequest(endpoint), QJsonDocument(body).toJson());
        QObject::connect(reply, &QNetworkReply::finished, authErr, [reply, session, rememberChk, authErr, refreshProfileUi, syncFromServer, switchPage] {
            const QByteArray raw = reply->readAll();
            const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            reply->deleteLater();
            const auto obj = QJsonDocument::fromJson(raw).object();
            if (code < 200 || code >= 300 || obj.value("token").toString().isEmpty()) {
                authErr->setText(obj.value("error").toString("Ошибка авторизации. Проверьте данные."));
                authErr->show();
                return;
            }
            const auto u = obj.value("user").toObject();
            session->token = obj.value("token").toString();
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
    QObject::connect(doLoginBtn, &QPushButton::clicked, window, [submitAuth] { submitAuth("/api/auth/login"); });
    QObject::connect(doRegBtn, &QPushButton::clicked, window, [submitAuth] { submitAuth("/api/auth/register"); });
    QObject::connect(doGoogleBtn, &QPushButton::clicked, window, [submitAuth] { submitAuth("/api/auth/google"); });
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
