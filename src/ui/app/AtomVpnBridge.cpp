#include "include/ui/app/AtomVpnBridge.hpp"

#include <QCheckBox>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSettings>
#include <QSslConfiguration>
#include <QStyle>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include "include/configs/sub/GroupUpdater.hpp"
#include "include/database/GroupsRepo.h"
#include "include/engine/EngineEvents.h"
#include "include/engine/services/GroupService.h"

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
    window->setStyleSheet(R"(
        QMainWindow, QDialog { background-color: #EEF2F7; color: #0F172A; font-family: 'Segoe UI'; }
        QWidget#centralwidget { background-color: #EEF2F7; }
        QMenuBar, QToolBar { background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 14px; padding: 6px; margin: 6px; }
        QToolButton, QPushButton {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #E2E8F0;
            border-radius: 12px; padding: 7px 14px; font-weight: 600;
        }
        QToolButton:hover, QPushButton:hover { background-color: #E0E7FF; color: #1E40AF; }
        QPushButton#atomPrimaryBtn { background-color: #1E40AF; color: #FFFFFF; border: none; font-weight: 700; }
        QPushButton#atomPrimaryBtn:hover { background-color: #1D4ED8; }
        QTabWidget::pane { background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 18px; padding: 8px; }
        QTabBar::tab { background: transparent; color: #475569; padding: 8px 16px; border-radius: 10px; font-weight: 600; }
        QTabBar::tab:selected { background: #1E40AF; color: #FFFFFF; }
        QTableView, QTreeView, QTextBrowser, QTextEdit, QLineEdit {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #E2E8F0; border-radius: 12px; padding: 6px;
        }
        QHeaderView::section { background-color: #F8FAFC; color: #475569; border: none; padding: 6px; font-weight: 700; }
    )");
}

static void upsertAtomSubscriptionGroup(const QString &subUrl) {
    if (subUrl.isEmpty()) return;
    int targetGroupId = -1;
    for (const int id : Configs::dataManager->groupsRepo->GetAllGroupIds()) {
        auto g = Configs::dataManager->groupsRepo->GetGroup(id);
        if (g && (g->name == "AtomVPN" || g->url == subUrl)) {
            targetGroupId = g->id;
            if (g->url != subUrl) {
                g->url = subUrl;
                Engine::GroupService::Save(g);
            }
            break;
        }
    }
    if (targetGroupId < 0) {
        auto g = Configs::GroupsRepo::NewGroup();
        g->name = "AtomVPN";
        g->url = subUrl;
        g->skip_auto_update = false;
        if (!Engine::GroupService::Add(g)) {
            targetGroupId = g->id;
            Engine::EngineEvents::SubscriptionNewGroup(g->id);
        }
    }
    if (targetGroupId >= 0) {
        Subscription::updater()->RefreshGroup(targetGroupId, nullptr, Subscription::GroupUpdater::Surface::Log);
    }
}

class AtomAuthDialog : public QDialog {
public:
    explicit AtomAuthDialog(QNetworkAccessManager *nam, QWidget *parent = nullptr)
        : QDialog(parent), m_nam(nam) {
        setWindowTitle("AtomVPN — Вход в аккаунт");
        setFixedSize(430, 440);
        setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(22, 22, 22, 22);
        lay->setSpacing(12);

        auto *title = new QLabel("AtomVPN");
        title->setStyleSheet("font-size: 24px; font-weight: 800; color: #1E40AF;");
        title->setAlignment(Qt::AlignCenter);
        lay->addWidget(title);

        auto *sub = new QLabel("Войдите или создайте аккаунт для синхронизации подписки с сайтом и ТГ-ботом");
        sub->setWordWrap(true);
        sub->setAlignment(Qt::AlignCenter);
        sub->setStyleSheet("color: #475569; font-size: 12px;");
        lay->addWidget(sub);

        auto *card = new QFrame(this);
        card->setStyleSheet("QFrame { background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 18px; }");
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(16, 16, 16, 16);
        cl->setSpacing(10);

        auto *modeRow = new QHBoxLayout();
        m_btnLoginTab = new QPushButton("Вход", card);
        m_btnRegTab = new QPushButton("Регистрация", card);
        modeRow->addWidget(m_btnLoginTab);
        modeRow->addWidget(m_btnRegTab);
        cl->addLayout(modeRow);

        m_loginEdit = new QLineEdit(card);
        m_loginEdit->setPlaceholderText("Логин (для регистрации)");
        m_loginEdit->setVisible(false);
        cl->addWidget(m_loginEdit);

        m_emailEdit = new QLineEdit(card);
        m_emailEdit->setPlaceholderText("Email или логин");
        cl->addWidget(m_emailEdit);

        m_passEdit = new QLineEdit(card);
        m_passEdit->setEchoMode(QLineEdit::Password);
        m_passEdit->setPlaceholderText("Пароль");
        cl->addWidget(m_passEdit);

        m_remChk = new QCheckBox("Запомнить вход", card);
        m_remChk->setChecked(true);
        cl->addWidget(m_remChk);

        m_errLbl = new QLabel(card);
        m_errLbl->setStyleSheet("color: #DC2626; font-size: 12px; border: none;");
        m_errLbl->setWordWrap(true);
        m_errLbl->setVisible(false);
        cl->addWidget(m_errLbl);

        m_submitBtn = new QPushButton("Войти", card);
        m_submitBtn->setObjectName("atomPrimaryBtn");
        cl->addWidget(m_submitBtn);

        m_googleBtn = new QPushButton("G   Войти через Google", card);
        cl->addWidget(m_googleBtn);

        lay->addWidget(card);

        connect(m_btnLoginTab, &QPushButton::clicked, this, [this] { setMode(false); });
        connect(m_btnRegTab, &QPushButton::clicked, this, [this] { setMode(true); });
        connect(m_submitBtn, &QPushButton::clicked, this, [this] { submitCredentials(); });
        connect(m_googleBtn, &QPushButton::clicked, this, [this] { submitGoogle(); });
        setMode(false);
    }

    UserSession resultSession() const { return m_session; }

private:
    void setMode(bool reg) {
        m_isReg = reg;
        m_loginEdit->setVisible(reg);
        m_submitBtn->setText(reg ? "Создать аккаунт" : "Войти");
        m_btnLoginTab->setObjectName(reg ? "" : "atomPrimaryBtn");
        m_btnRegTab->setObjectName(reg ? "atomPrimaryBtn" : "");
        m_btnLoginTab->style()->polish(m_btnLoginTab);
        m_btnRegTab->style()->polish(m_btnRegTab);
    }

    void handleAuthReply(QNetworkReply *reply) {
        const QByteArray raw = reply->readAll();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        reply->deleteLater();
        const auto doc = QJsonDocument::fromJson(raw);
        const auto obj = doc.object();
        if (code != 200 || !obj.value("ok").toBool()) {
            m_errLbl->setText(obj.value("error").toString("Ошибка авторизации."));
            m_errLbl->setVisible(true);
            return;
        }
        const auto u = obj.value("user").toObject();
        m_session.token = obj.value("token").toString();
        m_session.login = u.value("login").toString();
        m_session.email = u.value("email").toString();
        m_session.tariff = u.value("tariff").toString("Старт");
        m_session.expiresAt = u.value("expires_at").toString();
        m_session.subUrl = u.value("sub_url").toString();
        m_session.usedGb = u.value("traffic_used_gb").toDouble();
        m_session.totalGb = u.value("traffic_total_gb").toDouble(5.0);
        m_session.remember = m_remChk->isChecked();
        SaveSession(m_session);
        accept();
    }

    void submitCredentials() {
        m_errLbl->setVisible(false);
        QJsonObject body;
        QString path;
        if (m_isReg) {
            path = "/api/auth/register";
            body["login"] = m_loginEdit->text().trimmed();
            body["email"] = m_emailEdit->text().trimmed();
            body["password"] = m_passEdit->text();
        } else {
            path = "/api/auth/login";
            body["identifier"] = m_emailEdit->text().trimmed();
            body["password"] = m_passEdit->text();
        }
        auto *reply = m_nam->post(makeApiRequest(path), QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply] { handleAuthReply(reply); });
    }

    void submitGoogle() {
        m_errLbl->setVisible(false);
        QString em = m_emailEdit->text().trimmed();
        if (em.isEmpty()) em = "google-user@gmail.com";
        QJsonObject body;
        body["email"] = em;
        body["name"] = em.section('@', 0, 0);
        auto *reply = m_nam->post(makeApiRequest("/api/auth/google"), QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply] { handleAuthReply(reply); });
    }

    QNetworkAccessManager *m_nam;
    bool m_isReg = false;
    UserSession m_session;
    QPushButton *m_btnLoginTab = nullptr;
    QPushButton *m_btnRegTab = nullptr;
    QPushButton *m_submitBtn = nullptr;
    QPushButton *m_googleBtn = nullptr;
    QLineEdit *m_loginEdit = nullptr;
    QLineEdit *m_emailEdit = nullptr;
    QLineEdit *m_passEdit = nullptr;
    QCheckBox *m_remChk = nullptr;
    QLabel *m_errLbl = nullptr;
};

class AtomSupportDialog : public QDialog {
public:
    explicit AtomSupportDialog(QNetworkAccessManager *nam, QWidget *parent = nullptr)
        : QDialog(parent), m_nam(nam) {
        setWindowTitle("Поддержка AtomVPN (ИИ)");
        resize(760, 560);
        setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

        auto *split = new QHBoxLayout(this);
        split->setContentsMargins(16, 16, 16, 16);
        split->setSpacing(14);

        auto *leftCard = new QFrame(this);
        leftCard->setFixedWidth(230);
        leftCard->setStyleSheet("QFrame { background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 18px; }");
        auto *ll = new QVBoxLayout(leftCard);
        ll->setContentsMargins(14, 14, 14, 14);
        ll->setSpacing(8);
        auto *lt = new QLabel("Быстрые вопросы", leftCard);
        lt->setStyleSheet("border:none; font-weight:800; font-size:15px;");
        ll->addWidget(lt);

        for (const QString &q : {
                 QString("Какие есть тарифы и скидки?"),
                 QString("Как подключить подписку?"),
                 QString("Не подключается VPN, что делать?"),
                 QString("Как включить обход российских сайтов?"),
             }) {
            auto *qb = new QPushButton(q, leftCard);
            qb->setStyleSheet("text-align: left; font-size: 12px; background: #EFF6FF; color: #1E40AF; border: none;");
            connect(qb, &QPushButton::clicked, this, [this, q] { sendQuestion(q); });
            ll->addWidget(qb);
        }
        ll->addStretch(1);
        auto *siteBtn = new QPushButton("Открыть сайт AtomVPN ↗", leftCard);
        connect(siteBtn, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(QString::fromLatin1(kSiteBase) + "/#/help")); });
        ll->addWidget(siteBtn);
        split->addWidget(leftCard);

        auto *chatCard = new QFrame(this);
        chatCard->setStyleSheet("QFrame { background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 18px; }");
        auto *cl = new QVBoxLayout(chatCard);
        cl->setContentsMargins(14, 14, 14, 14);
        cl->setSpacing(10);

        m_chat = new QTextEdit(chatCard);
        m_chat->setReadOnly(true);
        m_chat->append("<b>AtomVPN:</b> Здравствуйте! Помогу с подключением, тарифами и настройкой AtomVPN.<br>");
        cl->addWidget(m_chat, 1);

        auto *row = new QHBoxLayout();
        m_inp = new QLineEdit(chatCard);
        m_inp->setPlaceholderText("Задайте вопрос про AtomVPN...");
        connect(m_inp, &QLineEdit::returnPressed, this, [this] {
            const QString t = m_inp->text().trimmed();
            m_inp->clear();
            sendQuestion(t);
        });
        row->addWidget(m_inp, 1);

        auto *sendBtn = new QPushButton("Отправить", chatCard);
        sendBtn->setObjectName("atomPrimaryBtn");
        connect(sendBtn, &QPushButton::clicked, this, [this] {
            const QString t = m_inp->text().trimmed();
            m_inp->clear();
            sendQuestion(t);
        });
        row->addWidget(sendBtn);
        cl->addLayout(row);
        split->addWidget(chatCard, 1);
    }

private:
    void sendQuestion(const QString &q) {
        if (q.isEmpty()) return;
        m_chat->append("<b>Вы:</b> " + q.toHtmlEscaped() + "<br>");
        QJsonObject body;
        body["message"] = q;
        auto *reply = m_nam->post(makeApiRequest("/api/ai"), QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            const auto doc = QJsonDocument::fromJson(reply->readAll());
            reply->deleteLater();
            const QString ans = doc.object().value("reply").toString("Не удалось получить ответ от поддержки.");
            m_chat->append("<b>AtomVPN:</b> " + ans.toHtmlEscaped() + "<br>");
        });
    }

    QNetworkAccessManager *m_nam;
    QTextEdit *m_chat = nullptr;
    QLineEdit *m_inp = nullptr;
};

void SetupAtomVpnIntegration(QMainWindow *window,
                             QToolButton *btnTesting,
                             QToolButton *btnRouting,
                             QToolButton *btnTools) {
    if (!window) return;
    ApplySoftBentoTheme(window);

    auto *nam = new QNetworkAccessManager(window);
    auto *session = new UserSession(LoadSession());

    auto applySimpleMode = [btnTesting, btnRouting, btnTools](bool simple) {
        if (btnTesting) btnTesting->setVisible(!simple);
        if (btnRouting) btnRouting->setVisible(!simple);
        if (btnTools) btnTools->setVisible(!simple);
    };
    applySimpleMode(!session->advancedMode);

    auto *bar = new QToolBar("AtomVPN", window);
    bar->setMovable(false);
    window->addToolBar(Qt::TopToolBarArea, bar);

    auto *accBtn = new QPushButton(window);
    auto updateAccBtn = [accBtn, session] {
        if (session->token.isEmpty()) {
            accBtn->setText("👤 Войти в AtomVPN");
        } else {
            accBtn->setText(QString("👤 %1 • %2 (%3)").arg(session->email, session->tariff, session->expiresAt));
        }
    };
    updateAccBtn();
    bar->addWidget(accBtn);

    auto *syncBtn = new QPushButton("↻ Синхронизировать подписку", window);
    bar->addWidget(syncBtn);

    auto *supBtn = new QPushButton("💬 Поддержка (ИИ)", window);
    supBtn->setObjectName("atomPrimaryBtn");
    bar->addWidget(supBtn);

    auto *advBtn = new QPushButton(session->advancedMode ? "Режим: Расширенный" : "Режим: Простой", window);
    bar->addWidget(advBtn);

    auto syncFromServer = [window, nam, session, updateAccBtn](bool interactive) {
        if (session->token.isEmpty()) return;
        auto *reply = nam->get(makeApiRequest("/api/sub/me", session->token));
        QObject::connect(reply, &QNetworkReply::finished, window, [window, reply, session, updateAccBtn, interactive] {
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
            updateAccBtn();
            upsertAtomSubscriptionGroup(session->subUrl);

            const QDate exp = QDate::fromString(session->expiresAt.left(10), "yyyy-MM-dd");
            if (exp.isValid()) {
                const int days = QDate::currentDate().daysTo(exp);
                if (days <= 5) {
                    QMessageBox::information(window, "AtomVPN — Напоминание",
                        days <= 0 ? "Подписка истекла. Пополните её на сайте AtomVPN."
                                  : QString("До конца подписки осталось %1 дн. Не забудьте пополнить!").arg(days));
                }
            }
            if (interactive) {
                QMessageBox::information(window, "AtomVPN", "Подписка синхронизирована: " + session->tariff);
            }
        });
    };

    QObject::connect(accBtn, &QPushButton::clicked, window, [window, nam, session, updateAccBtn, syncFromServer] {
        AtomAuthDialog dlg(nam, window);
        if (dlg.exec() == QDialog::Accepted) {
            *session = dlg.resultSession();
            updateAccBtn();
            syncFromServer(false);
        }
    });
    QObject::connect(syncBtn, &QPushButton::clicked, window, [syncFromServer] { syncFromServer(true); });
    QObject::connect(supBtn, &QPushButton::clicked, window, [window, nam] {
        AtomSupportDialog dlg(nam, window);
        dlg.exec();
    });
    QObject::connect(advBtn, &QPushButton::clicked, window, [session, advBtn, applySimpleMode] {
        session->advancedMode = !session->advancedMode;
        SaveSession(*session);
        applySimpleMode(!session->advancedMode);
        advBtn->setText(session->advancedMode ? "Режим: Расширенный" : "Режим: Простой");
    });

    QTimer::singleShot(400, window, [window, nam, session, updateAccBtn, syncFromServer] {
        if (session->token.isEmpty()) {
            AtomAuthDialog dlg(nam, window);
            if (dlg.exec() == QDialog::Accepted) {
                *session = dlg.resultSession();
                updateAccBtn();
                syncFromServer(false);
            }
        } else {
            syncFromServer(false);
        }
    });
}

} // namespace AtomVpn
