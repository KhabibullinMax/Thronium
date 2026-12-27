#include "include/ui/mainwindow.h"
#include "NkrVersion.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>

#include <memory>

#include "include/configs/common/Outbound.h"
#include "include/configs/generate.h"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/database/SettingsRepo.h"
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/services/SettingsService.h"
#include "include/engine/tests/TestRunner.h"
#include "include/global/CountryHelper.hpp"
#include "include/global/ExitLookup.hpp"
#include "include/global/RunningProfiles.hpp"
#include "include/global/Utils.hpp"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/utils/LatencyGrade.h"
#include "include/ui/utils/ServiceCheckHtml.h"
#include "include/ui/utils/ServiceIcons.h"
#include "include/ui/utils/ThemedIcon.hpp"
#include "include/ui/widget/DataView.hpp"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/ui/widget/ToggleSwitch.hpp"

namespace {
    QIcon makeHomeNavIcon() {
        const QColor fg = themeManager()->tokens.onSurface.isValid()
            ? themeManager()->tokens.onSurface
            : QApplication::palette().color(QPalette::WindowText);
        QPixmap pm(32, 32);
        pm.setDevicePixelRatio(2.0);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QPen pen(fg, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPainterPath roof;
        roof.moveTo(2.5, 8.0);
        roof.lineTo(8.0, 2.5);
        roof.lineTo(13.5, 8.0);
        p.drawPath(roof);
        QPainterPath house;
        house.moveTo(4.0, 7.2);
        house.lineTo(4.0, 13.5);
        house.lineTo(12.0, 13.5);
        house.lineTo(12.0, 7.2);
        p.drawPath(house);
        p.drawLine(QPointF(6.8, 13.5), QPointF(6.8, 9.8));
        p.drawLine(QPointF(6.8, 9.8), QPointF(9.2, 9.8));
        p.drawLine(QPointF(9.2, 9.8), QPointF(9.2, 13.5));
        return QIcon(pm);
    }

    QPushButton *makeNavButton(const QString &text, const QString &iconName, QWidget *parent) {
        auto *btn = new QPushButton(QStringLiteral("  ") + text, parent);
        btn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
        btn->setCheckable(true);
        btn->setFlat(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setMinimumHeight(34);
        btn->setIconSize(QSize(16, 16));
        if (!iconName.isEmpty()) {
            btn->setIcon(ThemedIcon(iconName));
        }
        btn->setProperty("modernNav", true);
        return btn;
    }

    QLabel *makeNavSectionLabel(const QString &text, QWidget *parent) {
        auto *lbl = new QLabel(text, parent);
        lbl->setProperty("modernNavSection", true);
        QFont f = lbl->font();
        if (f.pointSize() > 9) f.setPointSize(f.pointSize() - 2);
        f.setBold(true);
        lbl->setFont(f);
        lbl->setContentsMargins(10, 8, 6, 2);
        return lbl;
    }

    QToolButton *makeToolbarPill(const QString &text, QWidget *parent, bool accent = false) {
        auto *btn = new QToolButton(parent);
        btn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
        btn->setText(text);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        btn->setProperty("modernPill", true);
        if (accent) btn->setProperty("accent", true);
        return btn;
    }

    QPushButton *makeActionCard(const QString &title, const QString &subtitle, QWidget *parent) {
        auto *btn = new QPushButton(parent);
        btn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setProperty("modernCardBtn", true);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        btn->setFixedHeight(68);

        auto *lay = new QVBoxLayout(btn);
        lay->setContentsMargins(16, 12, 16, 12);
        lay->setSpacing(4);

        auto *titleLbl = new QLabel(title, btn);
        titleLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        QFont tf = titleLbl->font();
        tf.setBold(true);
        titleLbl->setFont(tf);
        lay->addWidget(titleLbl);

        if (!subtitle.isEmpty()) {
            auto *subLbl = new QLabel(subtitle, btn);
            subLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
            subLbl->setProperty("colorRole", "muted");
            QFont sf = subLbl->font();
            if (sf.pointSize() > 9) sf.setPointSize(sf.pointSize() - 1);
            subLbl->setFont(sf);
            subLbl->setWordWrap(true);
            lay->addWidget(subLbl);
        }
        return btn;
    }

    QFrame *makeSwitchRow(const QString &labelText, ToggleSwitch *&outSwitch, QWidget *parent, bool pillStyle = false,
                          const QString &subtitle = {}) {
        auto *frame = new QFrame(parent);
        frame->setProperty(pillStyle ? "modernSwitchPill" : "modernCard", true);
        if (pillStyle) frame->setFixedHeight(30);
        auto *lay = new QHBoxLayout(frame);
        lay->setContentsMargins(pillStyle ? 10 : 14, pillStyle ? 3 : 10, pillStyle ? 10 : 14, pillStyle ? 3 : 10);
        lay->setSpacing(8);
        if (subtitle.isEmpty()) {
            auto *lbl = new QLabel(labelText, frame);
            lay->addWidget(lbl);
            if (!pillStyle) lay->addStretch();
        } else {
            auto *col = new QVBoxLayout();
            col->setContentsMargins(0, 0, 0, 0);
            col->setSpacing(2);
            auto *lbl = new QLabel(labelText, frame);
            QFont f = lbl->font();
            f.setBold(true);
            lbl->setFont(f);
            auto *sub = new QLabel(subtitle, frame);
            sub->setProperty("colorRole", "muted");
            QFont sf = sub->font();
            if (sf.pointSize() > 9) sf.setPointSize(sf.pointSize() - 1);
            sub->setFont(sf);
            col->addWidget(lbl);
            col->addWidget(sub);
            lay->addLayout(col, 1);
        }
        outSwitch = new ToggleSwitch(frame);
        lay->addWidget(outSwitch);
        return frame;
    }

    void repolish(QWidget *w) {
        if (!w) return;
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
    }

    QString formatUptime(qint64 seconds) {
        if (seconds < 0) seconds = 0;
        const qint64 h = seconds / 3600;
        const qint64 m = (seconds % 3600) / 60;
        const qint64 s = seconds % 60;
        return QStringLiteral("%1:%2:%3")
            .arg(h, 2, 10, QLatin1Char('0'))
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }

    QString formatServerComboItem(const std::shared_ptr<Configs::Profile> &profile) {
        if (!profile || !profile->outbound) return {};
        QStringList parts;
        QString title = profile->outbound->DisplayName();
        if (!profile->test_country.isEmpty()) {
            const QString flag = CountryCodeToFlag(profile->test_country);
            if (!flag.isEmpty() && !title.contains(flag)) {
                title = flag + QLatin1Char(' ') + title;
            }
        }
        parts << title;
        const QString proto = profile->outbound->DisplayType();
        if (!proto.isEmpty()) parts << proto;
        if (profile->latency > 0) parts << QStringLiteral("%1 ms").arg(profile->latency);
        if (!profile->dl_speed.isEmpty() && profile->dl_speed != QLatin1String("N/A")) {
            parts << QStringLiteral("↓%1").arg(profile->dl_speed);
        }
        return parts.join(QStringLiteral("  ·  "));
    }
}

void MainWindow::setupModernUi() {
    auto *legacyRoot = centralWidget();
    auto *modernRoot = new QWidget(this);
    modernRoot->setObjectName(QStringLiteral("modernRoot"));

    // Preserve legacy container hidden so all hidden QActions/QMenus/CommandPalette hosts remain alive.
    if (legacyRoot) {
        legacyRoot->setParent(modernRoot);
        legacyRoot->hide();
    }

    auto *rootLayout = new QHBoxLayout(modernRoot);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ======================== LEFT SIDEBAR ========================
    auto *sidebar = new QFrame(modernRoot);
    m_sidebar = sidebar;
    sidebar->setObjectName(QStringLiteral("modernSidebar"));
    sidebar->setFixedWidth(204);
    auto *sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(10, 12, 10, 12);
    sideLay->setSpacing(3);

    // Clean brand row + collapse toggle
    auto *brandRow = new QHBoxLayout();
    brandRow->setContentsMargins(4, 2, 2, 8);
    brandRow->setSpacing(8);

    auto *brandBadge = new QLabel(QStringLiteral("T"), sidebar);
    brandBadge->setObjectName(QStringLiteral("modernBrandBadge"));
    brandBadge->setFixedSize(30, 30);
    brandBadge->setAlignment(Qt::AlignCenter);

    auto *brandTextWidget = new QWidget(sidebar);
    auto *brandTextCol = new QVBoxLayout(brandTextWidget);
    brandTextCol->setContentsMargins(0, 0, 0, 0);
    brandTextCol->setSpacing(0);
    auto *brandTitle = new QLabel(QStringLiteral("Thronium"), brandTextWidget);
    QFont brandFont = brandTitle->font();
    brandFont.setBold(true);
    brandFont.setPointSize(brandFont.pointSize() + 1);
    brandTitle->setFont(brandFont);
    brandTextCol->addWidget(brandTitle);

    const QString versionStr = QStringLiteral(NKR_VERSION).isEmpty()
        ? QStringLiteral("dev")
        : (QStringLiteral("v") + QStringLiteral(NKR_VERSION));
    auto *brandVer = new QLabel(versionStr, brandTextWidget);
    brandVer->setProperty("colorRole", "muted");
    QFont verFont = brandVer->font();
    if (verFont.pointSize() > 9) verFont.setPointSize(verFont.pointSize() - 2);
    brandVer->setFont(verFont);
    brandTextCol->addWidget(brandVer);

    auto *collapseBtn = new QToolButton(sidebar);
    collapseBtn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    collapseBtn->setProperty("modernSubtle", true);
    collapseBtn->setCursor(Qt::PointingHandCursor);
    collapseBtn->setText(QStringLiteral("«"));
    collapseBtn->setToolTip(tr("Collapse sidebar"));
    collapseBtn->setFixedSize(26, 26);

    brandRow->addWidget(brandBadge);
    brandRow->addWidget(brandTextWidget, 1);
    brandRow->addWidget(collapseBtn);
    sideLay->addLayout(brandRow);

    // Navigation items grouped into Main & Monitoring
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    auto *navHome        = makeNavButton(tr("Home"),          QString(),                            sidebar);
    navHome->setIcon(makeHomeNavIcon());
    auto *navProfiles    = makeNavButton(tr("Profiles"),      QStringLiteral("folders"),            sidebar);
    auto *navRouting     = makeNavButton(tr("Routing"),       QStringLiteral("route"),              sidebar);
    auto *navConnections = makeNavButton(tr("Connections"),   QStringLiteral("arrow-left-right"),   sidebar);
    auto *navTraffic     = makeNavButton(tr("Traffic Graph"), QStringLiteral("sliders-horizontal"), sidebar);
    auto *navLogs        = makeNavButton(tr("Logs"),          QStringLiteral("menu"),               sidebar);
    auto *navTools       = makeNavButton(tr("Tools"),         QStringLiteral("wrench"),             sidebar);
    auto *navSettings    = makeNavButton(tr("Settings"),      QStringLiteral("settings"),           sidebar);
    m_navConnectionsBtn = navConnections;

    struct NavMeta { QPushButton *btn; QString label; };
    const QList<NavMeta> navItems = {
        {navHome, tr("Home")},
        {navProfiles, tr("Profiles")},
        {navRouting, tr("Routing")},
        {navConnections, tr("Connections")},
        {navTraffic, tr("Traffic Graph")},
        {navLogs, tr("Logs")},
        {navTools, tr("Tools")},
        {navSettings, tr("Settings")},
    };
    for (const auto &item : navItems) {
        item.btn->setToolTip(item.label);
    }

    m_navGroup->addButton(navHome, PageHome);
    m_navGroup->addButton(navProfiles, PageProfiles);
    m_navGroup->addButton(navRouting, PageRouting);
    m_navGroup->addButton(navConnections, PageConnections);
    m_navGroup->addButton(navTraffic, PageTraffic);
    m_navGroup->addButton(navLogs, PageLogs);
    m_navGroup->addButton(navTools, PageTools);
    m_navGroup->addButton(navSettings, PageSettings);

    auto *secMainLbl = makeNavSectionLabel(tr("Main"), sidebar);
    auto *secMonLbl  = makeNavSectionLabel(tr("Monitoring"), sidebar);

    sideLay->addWidget(secMainLbl);
    sideLay->addWidget(navHome);
    sideLay->addWidget(navProfiles);
    sideLay->addWidget(navRouting);

    sideLay->addWidget(secMonLbl);
    sideLay->addWidget(navConnections);
    sideLay->addWidget(navTraffic);
    sideLay->addWidget(navLogs);
    sideLay->addWidget(navTools);

    navHome->setChecked(true);

    sideLay->addStretch(1);
    sideLay->addWidget(navSettings);

    // Compact bottom status card (clickable inbound + live speed only while running)
    auto *statusCard = new QFrame(sidebar);
    statusCard->setProperty("modernCard", true);
    auto *statusLay = new QVBoxLayout(statusCard);
    statusLay->setContentsMargins(10, 8, 10, 8);
    statusLay->setSpacing(4);

    ui->label_inbound->setParent(statusCard);
    ui->label_inbound->setWordWrap(true);
    ui->label_inbound->setProperty("colorRole", "muted");
    ui->label_inbound->setCursor(Qt::PointingHandCursor);
    ui->label_inbound->installEventFilter(this);

    ui->label_speed->setParent(statusCard);
    ui->label_speed->setWordWrap(true);
    ui->label_speed->setVisible(false);

    statusLay->addWidget(ui->label_inbound);
    statusLay->addWidget(ui->label_speed);
    sideLay->addWidget(statusCard);

    connect(collapseBtn, &QToolButton::clicked, this, [this, sidebar, brandBadge, brandTextWidget, collapseBtn, secMainLbl, secMonLbl, statusCard, navItems] {
        m_sidebarCollapsed = !m_sidebarCollapsed;
        sidebar->setFixedWidth(m_sidebarCollapsed ? 60 : 204);
        brandBadge->setVisible(!m_sidebarCollapsed);
        brandTextWidget->setVisible(!m_sidebarCollapsed);
        secMainLbl->setVisible(!m_sidebarCollapsed);
        secMonLbl->setVisible(!m_sidebarCollapsed);
        statusCard->setVisible(!m_sidebarCollapsed);
        collapseBtn->setText(m_sidebarCollapsed ? QStringLiteral("»") : QStringLiteral("«"));
        collapseBtn->setToolTip(m_sidebarCollapsed ? tr("Expand sidebar") : tr("Collapse sidebar"));
        for (const auto &item : navItems) {
            if (m_sidebarCollapsed) {
                item.btn->setText(QString());
            } else if (item.btn == m_navConnectionsBtn && m_connTotal > 0) {
                item.btn->setText(QStringLiteral("  %1 (%2)").arg(item.label).arg(m_connTotal));
            } else {
                item.btn->setText(QStringLiteral("  ") + item.label);
            }
        }
        if (m_navStack && m_navStack->currentIndex() == PageProfiles) {
            refresh_proxy_list_column_size();
        }
    });

    rootLayout->addWidget(sidebar);

    // ======================== RIGHT MAIN COLUMN ========================
    auto *mainCol = new QWidget(modernRoot);
    auto *mainLay = new QVBoxLayout(mainCol);
    mainLay->setContentsMargins(0, 0, 0, 0);
    mainLay->setSpacing(0);

    // ---------------- COMPACT MINI HEADER (hidden on Home, shown on other tabs) ----------------
    m_miniHeader = new QFrame(mainCol);
    m_miniHeader->setObjectName(QStringLiteral("modernHeader"));
    m_miniHeader->setFixedHeight(44);
    auto *headerLay = new QHBoxLayout(m_miniHeader);
    headerLay->setContentsMargins(14, 6, 14, 6);
    headerLay->setSpacing(10);

    m_miniDot = new QLabel(m_miniHeader);
    m_miniDot->setObjectName(QStringLiteral("modernMiniDot"));
    m_miniDot->setFixedSize(9, 9);
    headerLay->addWidget(m_miniDot);

    m_miniServerLbl = new QLabel(tr("Not Running"), m_miniHeader);
    QFont miniSrvFont = m_miniServerLbl->font();
    miniSrvFont.setBold(true);
    m_miniServerLbl->setFont(miniSrvFont);
    headerLay->addWidget(m_miniServerLbl);

    m_exitIpBtn = new QToolButton(m_miniHeader);
    m_exitIpBtn->setObjectName(QStringLiteral("modernExitIpBtn"));
    m_exitIpBtn->setCursor(Qt::PointingHandCursor);
    m_exitIpBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_exitIpBtn->setText(tr("Exit IP: —"));
    m_exitIpBtn->setToolTip(tr("Click to copy exit IP (or detect if unknown)"));
    const auto copyOrLookupExitIp = [this](QWidget *anchor) {
        const auto running = runningSnapshot();
        QString ip;
        if (running) {
            ip = !running->runningExitIp.isEmpty() ? running->runningExitIp : running->ip_out;
        }
        if (ip.isEmpty()) {
            triggerActiveExitIpLookup();
            return;
        }
        if (auto *cb = QApplication::clipboard()) cb->setText(ip);
        QToolTip::showText(QCursor::pos(), tr("Copied: %1").arg(ip), anchor);
    };
    connect(m_exitIpBtn, &QToolButton::clicked, this, [this, copyOrLookupExitIp] { copyOrLookupExitIp(m_exitIpBtn); });

    m_exitIpRefreshBtn = new QToolButton(m_miniHeader);
    m_exitIpRefreshBtn->setProperty("modernSubtle", true);
    m_exitIpRefreshBtn->setCursor(Qt::PointingHandCursor);
    m_exitIpRefreshBtn->setText(QStringLiteral("↻"));
    m_exitIpRefreshBtn->setToolTip(tr("Refresh exit IP and geo-location"));
    connect(m_exitIpRefreshBtn, &QToolButton::clicked, this, &MainWindow::triggerActiveExitIpLookup);

    m_routePillBtn = new QToolButton(m_miniHeader);
    m_routePillBtn->setObjectName(QStringLiteral("modernRouteBtn"));
    m_routePillBtn->setCursor(Qt::PointingHandCursor);
    m_routePillBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_routePillBtn->setToolTip(tr("Open routing profiles"));
    connect(m_routePillBtn, &QToolButton::clicked, this, [this] { switchModernPage(PageRouting); });

    headerLay->addWidget(m_exitIpBtn);
    headerLay->addWidget(m_exitIpRefreshBtn);
    headerLay->addWidget(m_routePillBtn);
    headerLay->addStretch(1);

    // Compact TUN & System Proxy pill switches
    auto *tunPill = makeSwitchRow(tr("TUN"), m_tunSwitch, m_miniHeader, true);
    connect(m_tunSwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setTun(checked);
    });
    auto *proxyPill = makeSwitchRow(tr("System proxy"), m_sysProxySwitch, m_miniHeader, true);
    connect(m_sysProxySwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setSystemProxy(checked);
    });
    headerLay->addWidget(tunPill);
    headerLay->addWidget(proxyPill);

    m_connectBtn = new QPushButton(tr("Connect"), m_miniHeader);
    m_connectBtn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    m_connectBtn->setObjectName(QStringLiteral("modernConnectBtn"));
    m_connectBtn->setCursor(Qt::PointingHandCursor);
    m_connectBtn->setFocusPolicy(Qt::NoFocus);
    m_connectBtn->setFixedHeight(30);
    m_connectBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_connectBtn, &QPushButton::clicked, this, [this] {
        if (runningSnapshot() != nullptr || connection()->connectionState() == ConnectionState::Connecting) {
            ui->toolButton_startstop->click();
        } else if (m_homeSelectedProfileId >= 0 && Configs::dataManager->profilesRepo->GetProfile(m_homeSelectedProfileId) != nullptr) {
            profile_start(m_homeSelectedProfileId);
        } else {
            ui->toolButton_startstop->click();
        }
    });
    connect(m_connectBtn, &QWidget::customContextMenuRequested, this, [this] { show_startstop_menu(); });
    headerLay->addWidget(m_connectBtn);

    m_miniHeader->setVisible(false); // Hidden on default Home page
    mainLay->addWidget(m_miniHeader);

    // ---------------- STACKED CONTENT PAGES ----------------
    m_navStack = new QStackedWidget(mainCol);

    QFont secFont = font();
    secFont.setBold(true);
    secFont.setPointSize(secFont.pointSize() + 1);

    // ======================== PAGE 0: HOME ========================
    m_pageHome = new QWidget(m_navStack);
    auto *homeOuter = new QVBoxLayout(m_pageHome);
    homeOuter->setContentsMargins(0, 0, 0, 0);

    auto *homeScroll = new QScrollArea(m_pageHome);
    homeScroll->setFrameShape(QFrame::NoFrame);
    homeScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    homeScroll->setWidgetResizable(true);
    auto *homeBody = new QWidget(homeScroll);
    auto *homeLay = new QVBoxLayout(homeBody);
    homeLay->setContentsMargins(18, 16, 18, 16);
    homeLay->setSpacing(12);

    // --- Hero Card: Big Connect Button + Server Selector + TUN/Proxy ---
    auto *heroCard = new QFrame(homeBody);
    heroCard->setProperty("modernCard", true);
    auto *heroLay = new QHBoxLayout(heroCard);
    heroLay->setContentsMargins(20, 18, 20, 18);
    heroLay->setSpacing(20);

    auto *heroLeft = new QVBoxLayout();
    heroLeft->setContentsMargins(0, 0, 0, 0);
    heroLeft->setSpacing(6);
    heroLeft->setAlignment(Qt::AlignCenter);

    m_homeConnectBtn = new QPushButton(QStringLiteral("⏻\n") + tr("Connect"), heroCard);
    m_homeConnectBtn->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    m_homeConnectBtn->setObjectName(QStringLiteral("modernHeroConnectBtn"));
    m_homeConnectBtn->setFixedSize(120, 120);
    m_homeConnectBtn->setCursor(Qt::PointingHandCursor);
    m_homeConnectBtn->setFocusPolicy(Qt::NoFocus);
    m_homeConnectBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_homeConnectBtn, &QPushButton::clicked, this, [this] {
        const auto connState = connection()->connectionState();
        if (runningSnapshot() != nullptr || connState == ConnectionState::Connecting) {
            profile_stop(false, false, true);
        } else {
            const int targetId = m_homeServerCombo && m_homeServerCombo->currentData().isValid()
                ? m_homeServerCombo->currentData().toInt()
                : get_profile_to_start();
            profile_start(targetId);
        }
    });
    connect(m_homeConnectBtn, &QWidget::customContextMenuRequested, this, [this] { show_startstop_menu(); });

    m_homeStatusLbl = new QLabel(tr("Not Running"), heroCard);
    m_homeStatusLbl->setAlignment(Qt::AlignCenter);
    QFont stFont = m_homeStatusLbl->font();
    stFont.setBold(true);
    m_homeStatusLbl->setFont(stFont);

    m_homeUptimeLbl = new QLabel(tr("Click to connect"), heroCard);
    m_homeUptimeLbl->setAlignment(Qt::AlignCenter);
    m_homeUptimeLbl->setProperty("colorRole", "muted");
    QFont upFont = m_homeUptimeLbl->font();
    if (upFont.pointSize() > 9) upFont.setPointSize(upFont.pointSize() - 1);
    m_homeUptimeLbl->setFont(upFont);

    heroLeft->addWidget(m_homeConnectBtn, 0, Qt::AlignHCenter);
    heroLeft->addWidget(m_homeStatusLbl);
    heroLeft->addWidget(m_homeUptimeLbl);
    heroLay->addLayout(heroLeft);

    auto *heroRight = new QVBoxLayout();
    heroRight->setContentsMargins(0, 0, 0, 0);
    heroRight->setSpacing(12);

    auto *srvTopRow = new QHBoxLayout();
    srvTopRow->setContentsMargins(0, 0, 0, 0);
    auto *srvTitle = new QLabel(tr("Active Server"), heroCard);
    srvTitle->setProperty("colorRole", "muted");
    QFont capFont = srvTitle->font();
    capFont.setBold(true);
    if (capFont.pointSize() > 9) capFont.setPointSize(capFont.pointSize() - 1);
    srvTitle->setFont(capFont);

    m_homeAllServersBtn = new QToolButton(heroCard);
    m_homeAllServersBtn->setObjectName(QStringLiteral("modernRouteBtn"));
    m_homeAllServersBtn->setCursor(Qt::PointingHandCursor);
    m_homeAllServersBtn->setText(tr("All servers →"));
    connect(m_homeAllServersBtn, &QToolButton::clicked, this, [this] { switchModernPage(PageProfiles); });

    srvTopRow->addWidget(srvTitle);
    srvTopRow->addStretch(1);
    srvTopRow->addWidget(m_homeAllServersBtn);
    heroRight->addLayout(srvTopRow);

    m_homeServerCombo = new QComboBox(heroCard);
    m_homeServerCombo->setMinimumHeight(38);
    m_homeServerCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_homeServerCombo->setMinimumContentsLength(14);
    m_homeServerCombo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(m_homeServerCombo, &QComboBox::activated, this, [this](int index) {
        if (index < 0 || !m_homeServerCombo) return;
        const int id = m_homeServerCombo->itemData(index).toInt();
        if (id < 0) return;
        m_homeSelectedProfileId = id;
        const auto running = runningSnapshot();
        if (running != nullptr && running->id != id) {
            profile_start(id);
        } else {
            refreshModernUi();
        }
    });
    heroRight->addWidget(m_homeServerCombo);

    auto *modeRow = new QHBoxLayout();
    modeRow->setSpacing(12);
    auto *homeTunCard = makeSwitchRow(tr("TUN mode"), m_homeTunSwitch, heroCard, false, tr("Route all system traffic"));
    connect(m_homeTunSwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setTun(checked);
    });
    auto *homeProxyCard = makeSwitchRow(tr("System proxy"), m_homeSysProxySwitch, heroCard, false, tr("HTTP/SOCKS for browsers"));
    connect(m_homeSysProxySwitch, &QAbstractButton::clicked, this, [this](bool checked) {
        connection()->setSystemProxy(checked);
    });
    modeRow->addWidget(homeTunCard, 1);
    modeRow->addWidget(homeProxyCard, 1);
    heroRight->addLayout(modeRow);

    heroLay->addLayout(heroRight, 1);
    homeLay->addWidget(heroCard);

    // --- 4 Metric Cards (no charts) ---
    auto *metricsRow = new QHBoxLayout();
    metricsRow->setSpacing(12);

    const auto makeMetricCard = [&](const QString &title, QLabel *&valOut, QLabel *&subOut, QToolButton *actionBtn = nullptr, int valBoost = 2) -> QFrame* {
        auto *card = new QFrame(homeBody);
        card->setProperty("modernCard", true);
        card->setMinimumWidth(0);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(12, 10, 12, 10);
        lay->setSpacing(4);

        auto *top = new QHBoxLayout();
        top->setContentsMargins(0, 0, 0, 0);
        auto *tLbl = new QLabel(title, card);
        tLbl->setProperty("colorRole", "muted");
        QFont tf = tLbl->font();
        if (tf.pointSize() > 9) tf.setPointSize(tf.pointSize() - 1);
        tLbl->setFont(tf);
        top->addWidget(tLbl);
        top->addStretch(1);
        if (actionBtn) {
            actionBtn->setParent(card);
            top->addWidget(actionBtn);
        }
        lay->addLayout(top);

        valOut = new QLabel(QStringLiteral("—"), card);
        valOut->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        QFont vf = valOut->font();
        vf.setBold(true);
        vf.setPointSize(vf.pointSize() + valBoost);
        valOut->setFont(vf);
        lay->addWidget(valOut);

        subOut = new QLabel(QString(), card);
        subOut->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        subOut->setProperty("colorRole", "muted");
        QFont sf = subOut->font();
        if (sf.pointSize() > 9) sf.setPointSize(sf.pointSize() - 1);
        subOut->setFont(sf);
        lay->addWidget(subOut);
        return card;
    };

    // Card 1: Latency
    auto *latRefreshBtn = new QToolButton();
    latRefreshBtn->setProperty("modernSubtle", true);
    latRefreshBtn->setCursor(Qt::PointingHandCursor);
    latRefreshBtn->setText(QStringLiteral("↻"));
    latRefreshBtn->setToolTip(tr("Test latency"));
    connect(latRefreshBtn, &QToolButton::clicked, this, [this] {
        const auto running = runningSnapshot();
        const int id = running ? running->id : m_homeSelectedProfileId;
        if (id >= 0) tests()->runUrlTests({id});
    });
    metricsRow->addWidget(makeMetricCard(tr("Latency"), m_homeLatencyVal, m_homeLatencySub, latRefreshBtn), 1);

    // Card 2: Exit IP
    {
        auto *ipCard = new QFrame(homeBody);
        ipCard->setProperty("modernCard", true);
        ipCard->setMinimumWidth(0);
        auto *lay = new QVBoxLayout(ipCard);
        lay->setContentsMargins(12, 10, 12, 10);
        lay->setSpacing(4);

        auto *top = new QHBoxLayout();
        top->setContentsMargins(0, 0, 0, 0);
        auto *tLbl = new QLabel(tr("Exit IP"), ipCard);
        tLbl->setProperty("colorRole", "muted");
        QFont tf = tLbl->font();
        if (tf.pointSize() > 9) tf.setPointSize(tf.pointSize() - 1);
        tLbl->setFont(tf);
        m_homeExitIpRefreshBtn = new QToolButton(ipCard);
        m_homeExitIpRefreshBtn->setProperty("modernSubtle", true);
        m_homeExitIpRefreshBtn->setCursor(Qt::PointingHandCursor);
        m_homeExitIpRefreshBtn->setText(QStringLiteral("↻"));
        m_homeExitIpRefreshBtn->setToolTip(tr("Refresh exit IP and geo-location"));
        connect(m_homeExitIpRefreshBtn, &QToolButton::clicked, this, [this] {
            if (runningSnapshot() != nullptr) {
                triggerActiveExitIpLookup();
            } else {
                const int targetId = m_homeSelectedProfileId >= 0 ? m_homeSelectedProfileId : get_profile_to_start();
                if (targetId >= 0) {
                    tests()->runIpTests({targetId}, [this] { runOnUiThread([this] { refreshModernUi(); }); });
                }
            }
        });
        top->addWidget(tLbl);
        top->addStretch(1);
        top->addWidget(m_homeExitIpRefreshBtn);
        lay->addLayout(top);

        m_homeExitIpBtn = new QToolButton(ipCard);
        m_homeExitIpBtn->setObjectName(QStringLiteral("modernExitIpBtn"));
        m_homeExitIpBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_homeExitIpBtn->setCursor(Qt::PointingHandCursor);
        m_homeExitIpBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        m_homeExitIpBtn->setText(QStringLiteral("—"));
        QFont ipf = m_homeExitIpBtn->font();
        ipf.setBold(true);
        ipf.setPointSize(ipf.pointSize() + 1);
        m_homeExitIpBtn->setFont(ipf);
        connect(m_homeExitIpBtn, &QToolButton::clicked, this, [this, copyOrLookupExitIp] { copyOrLookupExitIp(m_homeExitIpBtn); });
        lay->addWidget(m_homeExitIpBtn);

        m_homeExitGeoLbl = new QLabel(tr("No active tunnel"), ipCard);
        m_homeExitGeoLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_homeExitGeoLbl->setProperty("colorRole", "muted");
        QFont sf = m_homeExitGeoLbl->font();
        if (sf.pointSize() > 9) sf.setPointSize(sf.pointSize() - 1);
        m_homeExitGeoLbl->setFont(sf);
        lay->addWidget(m_homeExitGeoLbl);
        metricsRow->addWidget(ipCard, 1);
    }

    // Card 3: Connections
    auto *connsOpenBtn = new QToolButton();
    connsOpenBtn->setProperty("modernSubtle", true);
    connsOpenBtn->setCursor(Qt::PointingHandCursor);
    connsOpenBtn->setText(QStringLiteral("→"));
    connsOpenBtn->setToolTip(tr("Open connections"));
    connect(connsOpenBtn, &QToolButton::clicked, this, [this] { switchModernPage(PageConnections); });
    metricsRow->addWidget(makeMetricCard(tr("Connections"), m_homeConnsVal, m_homeConnsSub, connsOpenBtn), 1);

    // Card 4: Speed & Traffic
    auto *speedTestBtn = new QToolButton();
    speedTestBtn->setProperty("modernSubtle", true);
    speedTestBtn->setCursor(Qt::PointingHandCursor);
    speedTestBtn->setText(QStringLiteral("↻"));
    speedTestBtn->setToolTip(tr("Speed test current connection"));
    connect(speedTestBtn, &QToolButton::clicked, this, [this] {
        if (runningSnapshot() != nullptr) {
            tests()->runSpeedTests({}, true);
        } else if (m_homeSelectedProfileId >= 0) {
            tests()->runSpeedTests({m_homeSelectedProfileId});
        }
    });
    metricsRow->addWidget(makeMetricCard(tr("Speed & Traffic"), m_homeSpeedVal, m_homeTrafficSub, speedTestBtn, 0), 1);

    homeLay->addLayout(metricsRow);

    // --- Bottom Row: Services Availability (7) + Routing (5) ---
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(14);

    // Services card
    auto *svcCard = new QFrame(homeBody);
    svcCard->setProperty("modernCard", true);
    auto *svcLay = new QVBoxLayout(svcCard);
    svcLay->setContentsMargins(16, 14, 16, 14);
    svcLay->setSpacing(10);

    auto *svcHeader = new QHBoxLayout();
    svcHeader->setContentsMargins(0, 0, 0, 0);
    auto *svcTitleCol = new QVBoxLayout();
    svcTitleCol->setContentsMargins(0, 0, 0, 0);
    svcTitleCol->setSpacing(2);
    auto *svcTitle = new QLabel(tr("Service Availability"), svcCard);
    QFont cardTitleFont = svcTitle->font();
    cardTitleFont.setBold(true);
    svcTitle->setFont(cardTitleFont);
    m_homeServiceMetaLbl = new QLabel(tr("Not checked yet"), svcCard);
    m_homeServiceMetaLbl->setProperty("colorRole", "muted");
    QFont metaFont = m_homeServiceMetaLbl->font();
    if (metaFont.pointSize() > 9) metaFont.setPointSize(metaFont.pointSize() - 1);
    m_homeServiceMetaLbl->setFont(metaFont);
    svcTitleCol->addWidget(svcTitle);
    svcTitleCol->addWidget(m_homeServiceMetaLbl);

    m_homeServiceCheckBtn = makeToolbarPill(tr("Check"), svcCard);
    connect(m_homeServiceCheckBtn, &QToolButton::clicked, this, [this] {
        if (m_homeServiceChecking) return;
        const auto running = runningSnapshot();
        const int targetId = running ? running->id
            : (m_homeSelectedProfileId >= 0 ? m_homeSelectedProfileId : get_profile_to_start());
        if (targetId < 0) return;

        m_homeServiceChecking = true;
        refreshModernUi();
        QPointer<MainWindow> guard(this);
        auto onDone = [guard] {
            if (!guard) return;
            runOnUiThread([guard] {
                if (!guard) return;
                guard->m_homeServiceChecking = false;
                guard->refreshModernUi();
            });
        };
        const bool started = running != nullptr
            ? tests()->runCurrentServiceCheck(onDone)
            : tests()->runServiceChecks({targetId}, onDone);
        if (!started) {
            m_homeServiceChecking = false;
            refreshModernUi();
        }
    });
    svcHeader->addLayout(svcTitleCol, 1);
    svcHeader->addWidget(m_homeServiceCheckBtn);
    svcLay->addLayout(svcHeader);

    m_homeServiceStrip = new ServiceIconStrip(svcCard);
    m_homeServiceStrip->setMinimumHeight(26);
    svcLay->addWidget(m_homeServiceStrip);

    m_homeServiceSummaryLbl = new QLabel(tr("Connect or click Check to inspect service access"), svcCard);
    m_homeServiceSummaryLbl->setProperty("colorRole", "muted");
    m_homeServiceSummaryLbl->setFont(metaFont);
    m_homeServiceSummaryLbl->setWordWrap(true);
    svcLay->addWidget(m_homeServiceSummaryLbl);
    svcLay->addStretch(1);

    bottomRow->addWidget(svcCard, 7);

    // Routing card
    auto *routeCard = new QFrame(homeBody);
    routeCard->setProperty("modernCard", true);
    auto *rcLay = new QVBoxLayout(routeCard);
    rcLay->setContentsMargins(16, 14, 16, 14);
    rcLay->setSpacing(10);

    auto *rcHeader = new QHBoxLayout();
    rcHeader->setContentsMargins(0, 0, 0, 0);
    auto *rcTitle = new QLabel(tr("Routing"), routeCard);
    rcTitle->setFont(cardTitleFont);
    auto *rcLookupBtn = new QToolButton(routeCard);
    rcLookupBtn->setObjectName(QStringLiteral("modernRouteBtn"));
    rcLookupBtn->setCursor(Qt::PointingHandCursor);
    rcLookupBtn->setText(tr("Route lookup"));
    connect(rcLookupBtn, &QToolButton::clicked, ui->actionRule_Tester, &QAction::trigger);
    rcHeader->addWidget(rcTitle);
    rcHeader->addStretch(1);
    rcHeader->addWidget(rcLookupBtn);
    rcLay->addLayout(rcHeader);

    m_homeRouteCombo = new QComboBox(routeCard);
    m_homeRouteCombo->setMinimumHeight(34);
    m_homeRouteCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_homeRouteCombo->setMinimumContentsLength(10);
    m_homeRouteCombo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(m_homeRouteCombo, &QComboBox::activated, this, [this](int index) {
        if (index < 0 || !m_homeRouteCombo) return;
        const int rid = m_homeRouteCombo->itemData(index).toInt();
        connection()->chooseRoute(rid);
    });
    rcLay->addWidget(m_homeRouteCombo);

    const auto makeInfoRow = [&](const QString &label, QLabel *&valOut) {
        auto *row = new QHBoxLayout();
        row->setContentsMargins(0, 2, 0, 2);
        auto *k = new QLabel(label, routeCard);
        k->setProperty("colorRole", "muted");
        k->setFont(metaFont);
        valOut = new QLabel(QStringLiteral("—"), routeCard);
        valOut->setFont(metaFont);
        row->addWidget(k);
        row->addStretch(1);
        row->addWidget(valOut);
        rcLay->addLayout(row);
    };
    makeInfoRow(tr("Rules"), m_homeRouteRulesLbl);
    makeInfoRow(tr("Ad blocker"), m_homeAdblockStatusLbl);
    makeInfoRow(tr("WARP"), m_homeWarpStatusLbl);
    rcLay->addStretch(1);

    bottomRow->addWidget(routeCard, 5);
    homeLay->addLayout(bottomRow);
    homeLay->addStretch(1);

    homeScroll->setWidget(homeBody);
    homeOuter->addWidget(homeScroll);
    m_navStack->addWidget(m_pageHome);

    // ======================== PAGE 1: PROFILES ========================
    auto *pageProfiles = new QWidget(m_navStack);
    auto *profLay = new QVBoxLayout(pageProfiles);
    profLay->setContentsMargins(14, 12, 14, 12);
    profLay->setSpacing(8);

    auto *profToolbar = new QHBoxLayout();
    profToolbar->setContentsMargins(0, 0, 0, 0);
    profToolbar->setSpacing(6);

    auto *searchEdit = new QLineEdit(pageProfiles);
    searchEdit->setPlaceholderText(tr("Filter profiles..."));
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setMinimumWidth(180);
    connect(searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        nameFilterString = text;
        applyProfileFilters();
    });

    auto *testAllBtn = makeToolbarPill(tr("Test all"), pageProfiles);
    testAllBtn->setToolTip(tr("Run all tests (latency, exit IP, services, speed) for all profiles in the list"));
    connect(testAllBtn, &QToolButton::clicked, this, [this] {
        const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
        if (group == nullptr) return;
        const auto ids = group->DisplayedProfiles();
        if (ids.isEmpty()) return;
        Engine::TestRunner::CompoundPlan plan;
        plan.url = true;
        plan.ip = true;
        plan.services = true;
        plan.allEnabledServices = true;
        plan.filterByServices = false;
        plan.speed = true;
        tests()->runCompoundTests(ids, plan);
    });

    auto *moreTestBtn = makeToolbarPill(tr("Test") + QStringLiteral(" ▾"), pageProfiles);
    moreTestBtn->setMenu(ui->menu_test_group);
    moreTestBtn->setPopupMode(QToolButton::InstantPopup);

    auto *updateSubBtn = makeToolbarPill(tr("Update"), pageProfiles);
    updateSubBtn->setToolTip(tr("Update current subscription (Ctrl+U)"));
    connect(updateSubBtn, &QToolButton::clicked, ui->menu_update_subscription, &QAction::trigger);

    auto *addBtn = makeToolbarPill(tr("+ Add"), pageProfiles, true);
    auto *addMenu = new QMenu(addBtn);
    addMenu->addAction(ui->menu_add_from_input);
    addMenu->addAction(ui->menu_add_from_clipboard);
    addMenu->addAction(ui->actionAdd_profile_from_File);
    addMenu->addAction(ui->menu_scan_qr);
    addMenu->addSeparator();
    addMenu->addAction(ui->menu_add_subscription);
    addBtn->setMenu(addMenu);
    addBtn->setPopupMode(QToolButton::InstantPopup);

    // Consolidated overflow menu (Clean up + Groups + Program)
    auto *overflowBtn = makeToolbarPill(QStringLiteral("⋯"), pageProfiles);
    overflowBtn->setToolTip(tr("More actions"));
    auto *overflowMenu = new QMenu(overflowBtn);
    overflowMenu->addMenu(ui->menu_clean_up);
    overflowMenu->addMenu(ui->menuTesting);
    overflowMenu->addSeparator();
    overflowMenu->addMenu(ui->menu_program);
    overflowBtn->setMenu(overflowMenu);
    overflowBtn->setPopupMode(QToolButton::InstantPopup);

    profToolbar->addWidget(searchEdit, 1);
    profToolbar->addWidget(testAllBtn);
    profToolbar->addWidget(moreTestBtn);
    profToolbar->addWidget(updateSubBtn);
    profToolbar->addWidget(addBtn);
    profToolbar->addWidget(overflowBtn);
    profLay->addLayout(profToolbar);

    ui->data_view->setParent(pageProfiles);
    ui->data_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->data_view->setFixedHeight(qMax(44, ui->data_view->sizeHint().height() + 8));
    ui->data_view->setVisible(false);
    profLay->addWidget(ui->data_view);

    ui->tabWidget->setParent(pageProfiles);
    profLay->addWidget(ui->tabWidget, 1);
    m_navStack->addWidget(pageProfiles);

    // ======================== PAGE 2: ROUTING ========================
    auto *pageRouting = new QWidget(m_navStack);
    auto *routeOuter = new QVBoxLayout(pageRouting);
    routeOuter->setContentsMargins(16, 14, 16, 14);
    routeOuter->setSpacing(10);

    auto *routeHeader = new QHBoxLayout();
    auto *routeTitle = new QLabel(tr("Routing Profiles"), pageRouting);
    routeTitle->setFont(secFont);

    auto *btnRuleTest = makeToolbarPill(tr("Route lookup"), pageRouting);
    connect(btnRuleTest, &QToolButton::clicked, ui->actionRule_Tester, &QAction::trigger);
    auto *btnUpdateRules = makeToolbarPill(tr("Update rule-sets"), pageRouting);
    connect(btnUpdateRules, &QToolButton::clicked, ui->actionUpdate_Rule_Sets, &QAction::trigger);
    auto *btnEditRoute = makeToolbarPill(tr("Edit current profile"), pageRouting);
    connect(btnEditRoute, &QToolButton::clicked, ui->menu_edit_route, &QAction::trigger);
    auto *btnNetSettings = makeToolbarPill(tr("Network Settings"), pageRouting, true);
    connect(btnNetSettings, &QToolButton::clicked, ui->menu_routing_settings, &QAction::trigger);

    routeHeader->addWidget(routeTitle);
    routeHeader->addStretch(1);
    routeHeader->addWidget(btnRuleTest);
    routeHeader->addWidget(btnUpdateRules);
    routeHeader->addWidget(btnEditRoute);
    routeHeader->addWidget(btnNetSettings);
    routeOuter->addLayout(routeHeader);

    auto *routeScroll = new QScrollArea(pageRouting);
    routeScroll->setFrameShape(QFrame::NoFrame);
    routeScroll->setWidgetResizable(true);
    auto *routeCardsHost = new QWidget(routeScroll);
    m_routeCardsLayout = new QGridLayout(routeCardsHost);
    m_routeCardsLayout->setContentsMargins(0, 0, 0, 0);
    m_routeCardsLayout->setHorizontalSpacing(12);
    m_routeCardsLayout->setVerticalSpacing(12);
    routeScroll->setWidget(routeCardsHost);
    routeOuter->addWidget(routeScroll, 1);

    auto *routeQuickRow = new QHBoxLayout();
    routeQuickRow->setSpacing(12);
    auto *adblockCard = makeSwitchRow(tr("Enable ad blocker"), m_adblockSwitch, pageRouting);
    connect(m_adblockSwitch, &QAbstractButton::clicked, this, [this] { ui->actionAdblock->trigger(); });
    auto *warpCard = makeSwitchRow(tr("Enable WARP"), m_warpSwitch, pageRouting);
    connect(m_warpSwitch, &QAbstractButton::clicked, this, [this] { ui->actionWarp->trigger(); });
    routeQuickRow->addWidget(adblockCard, 1);
    routeQuickRow->addWidget(warpCard, 1);
    routeOuter->addLayout(routeQuickRow);
    m_navStack->addWidget(pageRouting);

    // ======================== PAGE 3: CONNECTIONS ========================
    m_pageConnections = new QWidget(m_navStack);
    auto *connLay = new QVBoxLayout(m_pageConnections);
    connLay->setContentsMargins(14, 12, 14, 12);
    connLay->setSpacing(8);
    ui->connections_tab->setParent(m_pageConnections);
    ui->connections_tab->show();
    connLay->addWidget(ui->connections_tab, 1);
    m_navStack->addWidget(m_pageConnections);

    // ======================== PAGE 4: TRAFFIC & RUNTIME STATS ========================
    auto *pageTraffic = new QWidget(m_navStack);
    auto *trafLay = new QVBoxLayout(pageTraffic);
    trafLay->setContentsMargins(14, 12, 14, 12);
    trafLay->setSpacing(8);
    auto *trafSplitter = new QSplitter(Qt::Vertical, pageTraffic);
    ui->graph_tab->setParent(trafSplitter);
    ui->graph_tab->show();
    ui->runtime_tab->setParent(trafSplitter);
    ui->runtime_tab->show();
    trafSplitter->setStretchFactor(0, 3);
    trafSplitter->setStretchFactor(1, 2);
    trafLay->addWidget(trafSplitter, 1);
    m_navStack->addWidget(pageTraffic);

    // ======================== PAGE 5: LOGS ========================
    auto *pageLogs = new QWidget(m_navStack);
    auto *logsLay = new QVBoxLayout(pageLogs);
    logsLay->setContentsMargins(14, 12, 14, 12);
    logsLay->setSpacing(8);
    ui->Logs->setParent(pageLogs);
    ui->Logs->show();
    if (ui->logToolbar) {
        ui->logToolbar->show();
        if (logJumpLatestButton && ui->logToolbarLayout) {
            logJumpLatestButton->setParent(ui->logToolbar);
            logJumpLatestButton->setProperty("modernPill", true);
            ui->logToolbarLayout->addWidget(logJumpLatestButton);
        }
    }
    logsLay->addWidget(ui->Logs, 1);
    m_navStack->addWidget(pageLogs);

    // ======================== PAGE 6: TOOLS ========================
    auto *pageTools = new QWidget(m_navStack);
    auto *toolsLay = new QVBoxLayout(pageTools);
    toolsLay->setContentsMargins(18, 16, 18, 16);
    toolsLay->setSpacing(12);

    auto *toolsTitle = new QLabel(tr("Tools"), pageTools);
    toolsTitle->setFont(secFont);
    toolsLay->addWidget(toolsTitle);

    auto *toolsGrid = new QGridLayout();
    toolsGrid->setHorizontalSpacing(12);
    toolsGrid->setVerticalSpacing(12);
    struct ToolDef { QString title; QString desc; QAction *action; };
    const QList<ToolDef> toolDefs = {
        {tr("Speed test current connection"), tr("Measure throughput through the active tunnel (F6)"), ui->actionSpeedtest_Current},
        {tr("Open web dashboard"), tr("Launch external core web dashboard"), ui->menu_open_dashboard},
        {tr("OTP Manager"), tr("Manage two-factor authentication codes"), ui->menu_otp_manager},
        {tr("Traffic Statistics"), tr("View historical traffic breakdown by profile"), ui->actionTraffic_Stats},
        {tr("Auto Selector Stats"), tr("Inspect automatic node selector status"), ui->actionAuto_Selector},
        {tr("Open config folder"), tr("Reveal configuration files and database directory"), ui->menu_open_config_folder},
    };
    for (int i = 0; i < toolDefs.size(); ++i) {
        auto *card = makeActionCard(toolDefs[i].title, toolDefs[i].desc, pageTools);
        QAction *act = toolDefs[i].action;
        connect(card, &QPushButton::clicked, act, &QAction::trigger);
        toolsGrid->addWidget(card, i / 2, i % 2);
    }
    toolsLay->addLayout(toolsGrid);
    toolsLay->addStretch(1);
    m_navStack->addWidget(pageTools);

    // ======================== PAGE 7: SETTINGS ========================
    auto *pageSettings = new QWidget(m_navStack);
    auto *setLay = new QVBoxLayout(pageSettings);
    setLay->setContentsMargins(18, 16, 18, 16);
    setLay->setSpacing(12);

    // Settings header WITH settings search button (moved out of sidebar)
    auto *setHeader = new QHBoxLayout();
    setHeader->setContentsMargins(0, 0, 0, 0);
    setHeader->setSpacing(12);

    auto *setTitle = new QLabel(tr("Settings & System"), pageSettings);
    setTitle->setFont(secFont);

#ifdef Q_OS_MACOS
    const QString shortcutHint = QStringLiteral("⌘K");
#else
    const QString shortcutHint = QStringLiteral("Ctrl+K");
#endif
    auto *settingsSearchBtn = makeToolbarPill(tr("Search settings...") + QStringLiteral("  ") + shortcutHint, pageSettings);
    settingsSearchBtn->setToolTip(tr("Search Settings & Commands (Ctrl+K)"));
    settingsSearchBtn->setMinimumWidth(220);
    connect(settingsSearchBtn, &QToolButton::clicked, this, &MainWindow::showCommandPalette);

    setHeader->addWidget(setTitle);
    setHeader->addStretch(1);
    setHeader->addWidget(settingsSearchBtn);
    setLay->addLayout(setHeader);

    // Quick system switches
    auto *sysRow = new QHBoxLayout();
    sysRow->setSpacing(12);
    auto *autorunCard = makeSwitchRow(tr("Start with system"), m_autorunSwitch, pageSettings);
    connect(m_autorunSwitch, &QAbstractButton::clicked, this, [this] { ui->actionStart_with_system->trigger(); });
    auto *rememberCard = makeSwitchRow(tr("Remember last profile"), m_rememberSwitch, pageSettings);
    connect(m_rememberSwitch, &QAbstractButton::clicked, this, [this] { ui->actionRemember_last_proxy->trigger(); });
    auto *lanCard = makeSwitchRow(tr("Allow LAN"), m_allowLanSwitch, pageSettings);
    connect(m_allowLanSwitch, &QAbstractButton::clicked, this, [this] { ui->actionAllow_LAN->trigger(); });
    sysRow->addWidget(autorunCard, 1);
    sysRow->addWidget(rememberCard, 1);
    sysRow->addWidget(lanCard, 1);
    setLay->addLayout(sysRow);

    // Quick theme switcher
    auto *themeCard = new QFrame(pageSettings);
    themeCard->setProperty("modernCard", true);
    auto *themeLay = new QHBoxLayout(themeCard);
    themeLay->setContentsMargins(14, 10, 14, 10);
    themeLay->setSpacing(8);

    auto *themeInfoCol = new QVBoxLayout();
    themeInfoCol->setContentsMargins(0, 0, 0, 0);
    themeInfoCol->setSpacing(2);
    auto *themeTitle = new QLabel(tr("Theme"), themeCard);
    themeTitle->setFont(cardTitleFont);
    auto *themeDesc = new QLabel(tr("Follow OS light/dark appearance using Thronium themes"), themeCard);
    themeDesc->setProperty("colorRole", "muted");
    themeDesc->setFont(metaFont);
    themeInfoCol->addWidget(themeTitle);
    themeInfoCol->addWidget(themeDesc);
    themeLay->addLayout(themeInfoCol, 1);

    const QList<QPair<QString, QString>> themeOptions = {
        {QStringLiteral("ModernDark"),  tr("Dark")},
        {QStringLiteral("ModernLight"), tr("Light")},
        {QStringLiteral("System"),      tr("System")},
    };
    auto themeButtons = std::make_shared<QList<QPair<QString, QToolButton*>>>();
    for (const auto &[themeName, themeLabel] : themeOptions) {
        auto *tBtn = makeToolbarPill(themeLabel, themeCard);
        if (themeName == QStringLiteral("System")) {
            tBtn->setToolTip(tr("Follow OS light/dark appearance using Thronium themes"));
        }
        connect(tBtn, &QToolButton::clicked, this, [themeName] {
            themeManager()->ApplyTheme(themeName);
            Engine::SettingsService::Update([themeName](Configs::SettingsValues &v) { v.theme = themeName; });
        });
        themeLay->addWidget(tBtn);
        themeButtons->append({themeName, tBtn});
    }
    const auto syncThemeButtons = [themeButtons](const QString &active) {
        for (const auto &[name, btn] : *themeButtons) {
            const bool isCurrent = active.compare(name, Qt::CaseInsensitive) == 0;
            if (btn->property("accent").toBool() != isCurrent) {
                btn->setProperty("accent", isCurrent);
                repolish(btn);
            }
        }
    };
    syncThemeButtons(themeManager()->current_theme);
    connect(themeManager(), &ThemeManager::themeChanged, this, syncThemeButtons);
    setLay->addWidget(themeCard);

    // Balanced 2x3 dialog launcher cards (no orphan 7th card)
    auto *setGrid = new QGridLayout();
    setGrid->setHorizontalSpacing(12);
    setGrid->setVerticalSpacing(12);
    const QList<ToolDef> setDefs = {
        {tr("Basic Settings"), tr("Theme, language, ports, core, shortcuts"), ui->menu_basic_settings},
        {tr("Tun Settings"), tr("TUN stack, MTU, DNS, process exclusions"), ui->menu_vpn_settings},
        {tr("Network Settings"), tr("Routing rules, DNS, WARP, adblock"), ui->menu_routing_settings},
        {tr("Preset Settings"), tr("Default templates and testing endpoints"), ui->menu_preset_settings},
        {tr("Integration Settings"), tr("Remote API, deep links, external tools"), ui->menu_integration_settings},
        {tr("Check for updates"), tr("Verify latest release version"), ui->actionCheck_For_Update},
    };
    for (int i = 0; i < setDefs.size(); ++i) {
        auto *card = makeActionCard(setDefs[i].title, setDefs[i].desc, pageSettings);
        QAction *act = setDefs[i].action;
        connect(card, &QPushButton::clicked, act, &QAction::trigger);
        setGrid->addWidget(card, i / 2, i % 2);
    }
    setLay->addLayout(setGrid);

    // Compact About footer strip
    auto *aboutFooter = new QFrame(pageSettings);
    aboutFooter->setProperty("modernCard", true);
    auto *aboutLay = new QHBoxLayout(aboutFooter);
    aboutLay->setContentsMargins(14, 10, 14, 10);
    aboutLay->setSpacing(10);

    auto *footBadge = new QLabel(QStringLiteral("T"), aboutFooter);
    footBadge->setObjectName(QStringLiteral("modernBrandBadge"));
    footBadge->setFixedSize(24, 24);
    footBadge->setAlignment(Qt::AlignCenter);

    auto *footInfo = new QLabel(QStringLiteral("Thronium %1").arg(versionStr), aboutFooter);
    footInfo->setFont(cardTitleFont);

    auto *footGh = new QToolButton(aboutFooter);
    footGh->setProperty("modernSubtle", true);
    footGh->setCursor(Qt::PointingHandCursor);
    footGh->setText(QStringLiteral("GitHub"));
    connect(footGh, &QToolButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/KhabibullinMax/Thronium")));
    });

    auto *footTg = new QToolButton(aboutFooter);
    footTg->setProperty("modernSubtle", true);
    footTg->setCursor(Qt::PointingHandCursor);
    footTg->setText(QStringLiteral("Telegram: @maxkhabibullin"));
    connect(footTg, &QToolButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://t.me/maxkhabibullin")));
    });

    auto *footAboutBtn = makeToolbarPill(tr("About"), aboutFooter);
    connect(footAboutBtn, &QToolButton::clicked, ui->actionAbout, &QAction::trigger);

    aboutLay->addWidget(footBadge);
    aboutLay->addWidget(footInfo);
    aboutLay->addStretch(1);
    aboutLay->addWidget(footGh);
    aboutLay->addWidget(footTg);
    aboutLay->addWidget(footAboutBtn);
    setLay->addWidget(aboutFooter);

    setLay->addStretch(1);
    m_navStack->addWidget(pageSettings);

    mainLay->addWidget(m_navStack, 1);
    rootLayout->addWidget(mainCol, 1);

    setCentralWidget(modernRoot);
    setMinimumSize(980, 640);
    if (width() < 980 || height() < 640) {
        resize(qMax(width(), 1060), qMax(height(), 680));
    }

    m_homeUptimeTimer = new QTimer(this);
    m_homeUptimeTimer->setInterval(1000);
    connect(m_homeUptimeTimer, &QTimer::timeout, this, [this] {
        if (!m_homeUptimeLbl || m_sessionStartedAt <= 0 || runningSnapshot() == nullptr) return;
        const qint64 elapsed = QDateTime::currentSecsSinceEpoch() - m_sessionStartedAt;
        m_homeUptimeLbl->setText(tr("Session %1").arg(formatUptime(elapsed)));
    });

    connect(m_navGroup, &QButtonGroup::idClicked, this, &MainWindow::switchModernPage);

    // Refresh icons when theme changes
    connect(themeManager(), &ThemeManager::themeChanged, this, [navHome, navProfiles, navRouting, navConnections, navTraffic, navLogs, navTools, navSettings] {
        navHome->setIcon(makeHomeNavIcon());
        navProfiles->setIcon(ThemedIcon(QStringLiteral("folders")));
        navRouting->setIcon(ThemedIcon(QStringLiteral("route")));
        navConnections->setIcon(ThemedIcon(QStringLiteral("arrow-left-right")));
        navTraffic->setIcon(ThemedIcon(QStringLiteral("sliders-horizontal")));
        navLogs->setIcon(ThemedIcon(QStringLiteral("menu")));
        navTools->setIcon(ThemedIcon(QStringLiteral("wrench")));
        navSettings->setIcon(ThemedIcon(QStringLiteral("settings")));
    });

    refreshModernHomeServers();
    refreshModernRoutingPage();
    refreshModernUi();
    syncConnectionViewState();
}

void MainWindow::switchModernPage(int index) {
    if (!m_navStack || index < 0 || index >= m_navStack->count()) return;
    m_navStack->setCurrentIndex(index);
    if (m_navGroup) {
        if (auto *btn = m_navGroup->button(index)) {
            const QSignalBlocker blocker(m_navGroup);
            btn->setChecked(true);
        }
    }
    if (m_miniHeader) {
        m_miniHeader->setVisible(index != PageHome);
    }
    if (index == PageHome) {
        refreshModernHomeServers();
        refreshModernUi();
    } else if (index == PageProfiles) {
        refresh_proxy_list_column_size();
    } else if (index == PageRouting) {
        refreshModernRoutingPage();
    }
    syncConnectionViewState();
}

void MainWindow::refreshModernHomeServers() {
    if (!m_homeServerCombo) return;
    const auto group = Configs::dataManager->groupsRepo->CurrentGroup();
    const auto running = runningSnapshot();

    const QSignalBlocker blocker(m_homeServerCombo);
    m_homeServerCombo->clear();

    if (!group) {
        if (m_homeAllServersBtn) m_homeAllServersBtn->setText(tr("All servers →"));
        return;
    }

    const auto ids = group->DisplayedProfiles();
    const auto profiles = Configs::dataManager->profilesRepo->GetProfileBatch(ids);
    QHash<int, std::shared_ptr<Configs::Profile>> byId;
    for (const auto &p : profiles) {
        if (p) byId.insert(p->id, p);
    }

    int preferredId = running ? running->id : m_homeSelectedProfileId;
    if (preferredId < 0) preferredId = get_profile_to_start();

    int selectIdx = -1;
    for (const int id : ids) {
        const auto p = byId.value(id);
        if (!p || !p->outbound) continue;
        const int idx = m_homeServerCombo->count();
        m_homeServerCombo->addItem(formatServerComboItem(p), id);
        if (id == preferredId) selectIdx = idx;
    }

    if (selectIdx < 0 && m_homeServerCombo->count() > 0) {
        selectIdx = 0;
    }
    if (selectIdx >= 0) {
        m_homeServerCombo->setCurrentIndex(selectIdx);
        m_homeSelectedProfileId = m_homeServerCombo->itemData(selectIdx).toInt();
    }
    if (m_homeAllServersBtn) {
        m_homeAllServersBtn->setText(tr("All servers (%1) →").arg(m_homeServerCombo->count()));
    }
}

void MainWindow::refreshModernRoutingPage() {
    const auto routes = Configs::dataManager->routesRepo->GetAllRouteProfiles();
    const int activeId = Configs::ActiveRouteId();

    // Update Home routing selector
    if (m_homeRouteCombo) {
        const QSignalBlocker blocker(m_homeRouteCombo);
        m_homeRouteCombo->clear();
        int activeIdx = -1;
        for (int i = 0; i < routes.size(); ++i) {
            m_homeRouteCombo->addItem(routes[i]->name, routes[i]->id);
            if (routes[i]->id == activeId) activeIdx = i;
        }
        if (activeIdx >= 0) m_homeRouteCombo->setCurrentIndex(activeIdx);
    }

    if (!m_routeCardsLayout) return;
    while (QLayoutItem *item = m_routeCardsLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) w->deleteLater();
        delete item;
    }
    for (int i = 0; i < routes.size(); ++i) {
        const auto &route = routes[i];
        const bool isActive = route->id == activeId;
        auto *card = makeActionCard(route->name, isActive ? tr("Active routing profile") : tr("Click to activate"), m_routeCardsLayout->parentWidget());
        card->setProperty("activeRoute", isActive);
        repolish(card);
        const int rid = route->id;
        connect(card, &QPushButton::clicked, this, [this, rid] {
            connection()->chooseRoute(rid);
        });
        m_routeCardsLayout->addWidget(card, i / 3, i % 3);
    }
}

void MainWindow::updateHomeConnectionCounts(const QList<Stats::ConnectionMetadata> &connections) {
    int direct = 0;
    for (const auto &c : connections) {
        if (c.outbound.compare(QStringLiteral("direct"), Qt::CaseInsensitive) == 0) {
            ++direct;
        }
    }
    m_connTotal = static_cast<int>(connections.size());
    m_connDirect = direct;
    m_connProxy = m_connTotal - direct;

    if (m_navConnectionsBtn) {
        if (m_sidebarCollapsed) {
            m_navConnectionsBtn->setText(QString());
        } else {
            const QString base = QStringLiteral("  ") + tr("Connections");
            m_navConnectionsBtn->setText(m_connTotal > 0 ? QStringLiteral("%1 (%2)").arg(base).arg(m_connTotal) : base);
        }
    }
    if (m_homeConnsVal && m_homeConnsSub) {
        m_homeConnsVal->setText(QString::number(m_connTotal));
        m_homeConnsSub->setText(m_connTotal > 0
            ? tr("%1 proxy · %2 direct").arg(m_connProxy).arg(m_connDirect)
            : tr("No active connections"));
    }
}

void MainWindow::updateHomeLiveTraffic(qint64 proxyDown, qint64 proxyUp, bool coreRunning) {
    m_liveProxyDown = coreRunning ? proxyDown : 0;
    m_liveProxyUp = coreRunning ? proxyUp : 0;
    if (!m_homeTrafficSub) return;
    if (coreRunning) {
        const auto running = runningSnapshot();
        const QString totalStr = running
            ? QStringLiteral("↓%1 ↑%2").arg(ReadableSize(running->traffic_downlink), ReadableSize(running->traffic_uplink))
            : QString();
        const QString rateStr = QStringLiteral("↓%1/s ↑%2/s").arg(ReadableSize(m_liveProxyDown), ReadableSize(m_liveProxyUp));
        m_homeTrafficSub->setText(totalStr.isEmpty() ? rateStr : (rateStr + QStringLiteral(" · ") + totalStr));
    }
}

void MainWindow::onConnectionStartedForModernUi(int profileId) {
    m_sessionStartedAt = QDateTime::currentSecsSinceEpoch();
    m_homeSelectedProfileId = profileId;
    if (m_homeUptimeTimer && !m_homeUptimeTimer->isActive()) {
        m_homeUptimeTimer->start();
    }
    refreshModernHomeServers();
    refreshModernUi();

    // Automatically run comprehensive diagnostics (exit IP + latency + services + speed) for the connected server.
    QPointer<MainWindow> guard(this);
    QTimer::singleShot(800, this, [guard, profileId] {
        if (!guard) return;
        const auto running = guard->runningSnapshot();
        if (!running || running->id != profileId) return;
        guard->triggerActiveExitIpLookup();
        guard->tests()->runCurrentProfileSuite([guard] {
            if (!guard) return;
            runOnUiThread([guard] {
                if (!guard) return;
                guard->refreshModernHomeServers();
                guard->refreshModernUi();
            });
        }, false);
    });
}

void MainWindow::onConnectionStoppedForModernUi() {
    m_sessionStartedAt = 0;
    if (m_homeUptimeTimer) m_homeUptimeTimer->stop();
    m_connTotal = 0;
    m_connProxy = 0;
    m_connDirect = 0;
    m_liveProxyDown = 0;
    m_liveProxyUp = 0;
    updateHomeConnectionCounts({});
    refreshModernUi();
}

void MainWindow::refreshModernUi() {
    const auto *settings = Configs::dataManager->settingsRepo.get();
    if (!settings) return;

    auto syncSwitch = [](ToggleSwitch *sw, bool val) {
        if (!sw) return;
        const QSignalBlocker blocker(sw);
        sw->setChecked(val);
    };

    const bool tunOn = settings->spmode_vpn;
    const bool sysProxyOn = settings->spmode_system_proxy;
    const bool adblockOn = settings->adblock_enable;
    const bool warpOn = Configs::ExitOf(settings->exit_through) == Configs::ExitThrough::Warp;

    syncSwitch(m_tunSwitch, tunOn);
    syncSwitch(m_sysProxySwitch, sysProxyOn);
    syncSwitch(m_homeTunSwitch, tunOn);
    syncSwitch(m_homeSysProxySwitch, sysProxyOn);
    syncSwitch(m_adblockSwitch, adblockOn);
    syncSwitch(m_warpSwitch, warpOn);
    syncSwitch(m_autorunSwitch, ui->actionStart_with_system->isChecked());
    syncSwitch(m_rememberSwitch, settings->remember_enable);
    syncSwitch(m_allowLanSwitch, QStringList{"::", "0.0.0.0"}.contains(settings->inbound_address));

    const auto running = runningSnapshot();
    const auto connState = connection()->connectionState();
    const bool connecting = connState == ConnectionState::Connecting;
    const bool disconnecting = connState == ConnectionState::Stopping;
    const bool stopHeld = connecting && connection()->stopPending();

    if (ui->label_speed) {
        ui->label_speed->setVisible(running != nullptr);
    }

    QString stateProp = QStringLiteral("idle");
    QString miniBtnLabel;
    QString heroBtnLabel;
    QString statusText;
    if (connecting && !stopHeld) {
        stateProp = QStringLiteral("busy");
        miniBtnLabel = tr("Connecting");
        heroBtnLabel = QStringLiteral("⏻\n") + tr("Connecting");
        statusText = tr("Connecting...");
    } else if (connecting || disconnecting) {
        stateProp = QStringLiteral("busy");
        miniBtnLabel = tr("Disconnecting");
        heroBtnLabel = QStringLiteral("⏻\n") + tr("Disconnecting");
        statusText = tr("Disconnecting...");
    } else if (running != nullptr) {
        stateProp = QStringLiteral("running");
        miniBtnLabel = tr("Disconnect");
        heroBtnLabel = QStringLiteral("⏻\n") + tr("Disconnect");
        statusText = tr("Connected");
        if (m_sessionStartedAt == 0) {
            m_sessionStartedAt = QDateTime::currentSecsSinceEpoch();
            if (m_homeUptimeTimer && !m_homeUptimeTimer->isActive()) m_homeUptimeTimer->start();
        }
    } else {
        miniBtnLabel = tr("Connect");
        heroBtnLabel = QStringLiteral("⏻\n") + tr("Connect");
        statusText = tr("Not Running");
    }

    const bool canTrigger = connecting || disconnecting || running != nullptr
        || m_homeSelectedProfileId >= 0 || get_profile_to_start() >= 0;

    if (m_connectBtn) {
        m_connectBtn->setText(miniBtnLabel);
        m_connectBtn->setEnabled(canTrigger);
        if (m_connectBtn->property("connState").toString() != stateProp) {
            m_connectBtn->setProperty("connState", stateProp);
            repolish(m_connectBtn);
        }
    }

    if (m_miniDot) {
        if (m_miniDot->property("connState").toString() != stateProp) {
            m_miniDot->setProperty("connState", stateProp);
            repolish(m_miniDot);
        }
    }

    if (m_miniServerLbl) {
        if (running && running->outbound) {
            QString srv = running->outbound->DisplayName();
            if (running->latency > 0) srv += QStringLiteral("  ·  %1 ms").arg(running->latency);
            m_miniServerLbl->setText(srv);
        } else {
            m_miniServerLbl->setText(statusText);
        }
    }

    if (m_homeConnectBtn) {
        m_homeConnectBtn->setText(heroBtnLabel);
        m_homeConnectBtn->setEnabled(canTrigger);
        if (m_homeConnectBtn->property("connState").toString() != stateProp) {
            m_homeConnectBtn->setProperty("connState", stateProp);
            repolish(m_homeConnectBtn);
        }
    }

    if (m_homeStatusLbl) {
        m_homeStatusLbl->setText(statusText);
        if (m_homeStatusLbl->property("connState").toString() != stateProp) {
            m_homeStatusLbl->setProperty("connState", stateProp);
            repolish(m_homeStatusLbl);
        }
    }

    if (m_homeUptimeLbl) {
        if (running != nullptr && m_sessionStartedAt > 0) {
            const qint64 elapsed = QDateTime::currentSecsSinceEpoch() - m_sessionStartedAt;
            m_homeUptimeLbl->setText(tr("Session %1").arg(formatUptime(elapsed)));
        } else {
            m_homeUptimeLbl->setText(tr("Click to connect"));
        }
    }

    // Active / selected profile for Home metrics
    std::shared_ptr<Configs::Profile> shownProfile = running;
    if (!shownProfile && m_homeSelectedProfileId >= 0) {
        shownProfile = Configs::dataManager->profilesRepo->GetProfile(m_homeSelectedProfileId);
    }

    // Update Home Latency card
    if (m_homeLatencyVal && m_homeLatencySub) {
        if (shownProfile && shownProfile->latency > 0) {
            m_homeLatencyVal->setText(QStringLiteral("%1 ms").arg(shownProfile->latency));
            const auto grade = latencyGradeOf(shownProfile->latency);
            const QString gradeProp = grade == LatencyGrade::Good ? QStringLiteral("good")
                                    : grade == LatencyGrade::Fair ? QStringLiteral("fair")
                                                                  : QStringLiteral("slow");
            if (m_homeLatencyVal->property("latencyGrade").toString() != gradeProp) {
                m_homeLatencyVal->setProperty("latencyGrade", gradeProp);
                repolish(m_homeLatencyVal);
            }
            const QString proto = shownProfile->outbound ? shownProfile->outbound->DisplayType() : QString();
            m_homeLatencySub->setText(proto.isEmpty() ? tr("Tested") : proto);
        } else if (shownProfile && shownProfile->latency < 0) {
            m_homeLatencyVal->setText(tr("Unavailable"));
            m_homeLatencyVal->setProperty("latencyGrade", QStringLiteral("slow"));
            repolish(m_homeLatencyVal);
            m_homeLatencySub->setText(shownProfile->outbound ? shownProfile->outbound->DisplayType() : QString());
        } else {
            m_homeLatencyVal->setText(QStringLiteral("—"));
            m_homeLatencyVal->setProperty("latencyGrade", QString());
            repolish(m_homeLatencyVal);
            m_homeLatencySub->setText(shownProfile && shownProfile->outbound ? shownProfile->outbound->DisplayType() : tr("Not tested"));
        }
    }

    // Update Exit IP (both mini header and Home card)
    const QString exitIp = shownProfile
        ? (!shownProfile->runningExitIp.isEmpty() ? shownProfile->runningExitIp : shownProfile->ip_out)
        : QString();
    QString exitGeo;
    if (shownProfile) {
        exitGeo = shownProfile->runningCountryInfo;
        if (exitGeo.isEmpty() && !shownProfile->test_country.isEmpty()) {
            const QString flag = CountryCodeToFlag(shownProfile->test_country);
            exitGeo = flag.isEmpty() ? shownProfile->test_country : (flag + QLatin1Char(' ') + shownProfile->test_country);
        }
    }

    if (m_exitIpBtn) {
        if (!running) {
            m_exitIpBtn->setText(tr("Exit IP: —"));
            m_exitIpBtn->setToolTip(tr("Start a profile to inspect exit IP and geo-location"));
        } else if (m_exitLookupInFlight) {
            m_exitIpBtn->setText(tr("Detecting exit IP..."));
        } else if (!exitGeo.isEmpty() && !exitIp.isEmpty()) {
            m_exitIpBtn->setText(QStringLiteral("%1 · %2").arg(exitGeo, exitIp));
        } else if (!exitGeo.isEmpty()) {
            m_exitIpBtn->setText(exitGeo);
        } else if (!exitIp.isEmpty()) {
            m_exitIpBtn->setText(exitIp);
        } else {
            m_exitIpBtn->setText(tr("Detect exit IP"));
        }
        m_exitIpBtn->setToolTip(exitIp.isEmpty() ? tr("Click to detect exit IP and geo-location")
                                                 : tr("Exit IP: %1 (click to copy)").arg(exitIp));
    }

    if (m_homeExitIpBtn && m_homeExitGeoLbl) {
        if (m_exitLookupInFlight && running) {
            m_homeExitIpBtn->setText(tr("Detecting..."));
            m_homeExitGeoLbl->setText(tr("Checking exit IP"));
        } else if (!exitIp.isEmpty()) {
            m_homeExitIpBtn->setText(exitIp);
            m_homeExitGeoLbl->setText(exitGeo.isEmpty() ? tr("Click IP to copy") : exitGeo);
        } else {
            m_homeExitIpBtn->setText(QStringLiteral("—"));
            m_homeExitGeoLbl->setText(running ? tr("Click ↻ to detect") : tr("No active tunnel"));
        }
        m_homeExitIpBtn->setToolTip(exitIp.isEmpty() ? tr("Click to detect exit IP and geo-location")
                                                     : tr("Exit IP: %1 (click to copy)").arg(exitIp));
    }

    // Update Home Connections card when idle
    if (m_homeConnsVal && m_homeConnsSub && running == nullptr) {
        m_homeConnsVal->setText(QStringLiteral("0"));
        m_homeConnsSub->setText(tr("No active connections"));
    }

    // Update Home Speed & Traffic card
    if (m_homeSpeedVal && m_homeTrafficSub) {
        if (shownProfile && (!shownProfile->dl_speed.isEmpty() || !shownProfile->ul_speed.isEmpty())) {
            m_homeSpeedVal->setText(shownProfile->DisplaySpeed());
        } else {
            m_homeSpeedVal->setText(QStringLiteral("—"));
        }
        if (running) {
            updateHomeLiveTraffic(m_liveProxyDown, m_liveProxyUp, true);
        } else if (shownProfile && (shownProfile->traffic_downlink > 0 || shownProfile->traffic_uplink > 0)) {
            m_homeTrafficSub->setText(QStringLiteral("↓%1 ↑%2")
                .arg(ReadableSize(shownProfile->traffic_downlink), ReadableSize(shownProfile->traffic_uplink)));
        } else {
            m_homeTrafficSub->setText(tr("No traffic yet"));
        }
    }

    // Update Home Services card
    if (m_homeServiceCheckBtn) {
        m_homeServiceCheckBtn->setEnabled(!m_homeServiceChecking && shownProfile != nullptr);
        m_homeServiceCheckBtn->setText(m_homeServiceChecking ? tr("Checking...") : tr("Check"));
    }
    if (m_homeServiceStrip && m_homeServiceMetaLbl && m_homeServiceSummaryLbl) {
        if (shownProfile) {
            const auto items = ServiceCheckHtml::items(*shownProfile);
            m_homeServiceStrip->setItems(items);
            if (m_homeServiceChecking) {
                m_homeServiceMetaLbl->setText(tr("Checking services..."));
            } else if (!items.isEmpty()) {
                int okCnt = 0, partCnt = 0, badCnt = 0;
                for (const auto &it : items) {
                    if (it.state == ServiceIcons::State::Access) ++okCnt;
                    else if (it.state == ServiceIcons::State::Partial) ++partCnt;
                    else if (it.state == ServiceIcons::State::NoAccess) ++badCnt;
                }
                const qint64 checkedAt = shownProfile->ServiceCheckedAt();
                m_homeServiceMetaLbl->setText(checkedAt > 0
                    ? tr("Checked at %1").arg(QDateTime::fromSecsSinceEpoch(checkedAt).toString(QStringLiteral("HH:mm")))
                    : tr("Last check results"));
                m_homeServiceSummaryLbl->setText(
                    tr("Available: %1 · Partial: %2 · Blocked: %3").arg(okCnt).arg(partCnt).arg(badCnt));
            } else {
                m_homeServiceMetaLbl->setText(tr("Not checked yet"));
                m_homeServiceSummaryLbl->setText(tr("Connect or click Check to inspect service access"));
            }
        } else {
            m_homeServiceStrip->setItems({});
            m_homeServiceMetaLbl->setText(tr("No server selected"));
            m_homeServiceSummaryLbl->setText(tr("Add or select a server to inspect service access"));
        }
    }

    // Update Routing (mini header pill + Home card)
    const int activeRouteId = Configs::ActiveRouteId();
    const auto activeRoute = Configs::dataManager->routesRepo->GetRouteProfile(activeRouteId);
    const QString routeName = activeRoute ? activeRoute->name : tr("Default");
    if (m_routePillBtn) {
        m_routePillBtn->setText(tr("Routing") + QStringLiteral(": ") + routeName);
    }
    if (m_homeRouteCombo) {
        const QSignalBlocker blocker(m_homeRouteCombo);
        const int idx = m_homeRouteCombo->findData(activeRouteId);
        if (idx >= 0) m_homeRouteCombo->setCurrentIndex(idx);
        else refreshModernRoutingPage();
    }
    if (m_homeRouteRulesLbl) {
        if (activeRoute) {
            const QString defOut = activeRoute->defaultOutboundID == Configs::directID ? tr("Direct") : tr("Proxy");
            m_homeRouteRulesLbl->setText(tr("%1 rules · Default: %2").arg(activeRoute->Rules.size()).arg(defOut));
        } else {
            m_homeRouteRulesLbl->setText(QStringLiteral("—"));
        }
    }
    if (m_homeAdblockStatusLbl) {
        m_homeAdblockStatusLbl->setText(adblockOn ? tr("Enabled") : tr("Disabled"));
    }
    if (m_homeWarpStatusLbl) {
        m_homeWarpStatusLbl->setText(warpOn ? tr("Enabled") : tr("Disabled"));
    }

    if (m_navStack && m_navStack->currentIndex() == PageRouting) {
        refreshModernRoutingPage();
    }
}

void MainWindow::triggerActiveExitIpLookup() {
    const auto running = runningSnapshot();
    if (!running) {
        ui->actionResolve_Selected_Out_IP->trigger();
        return;
    }
    if (m_exitLookupInFlight) return;
    m_exitLookupInFlight = true;
    if (m_exitIpRefreshBtn) m_exitIpRefreshBtn->setEnabled(false);
    if (m_homeExitIpRefreshBtn) m_homeExitIpRefreshBtn->setEnabled(false);
    refreshModernUi();

    const QString provider = Configs::dataManager->settingsRepo->exit_lookup_provider;
    QPointer<MainWindow> guard(this);
    runOnNewThread([guard, running, provider] {
        QString error;
        const auto info = Configs_network::LookupExit(provider, &error);
        const QString text = info.hasCountry() ? Configs_network::ExitLocationText(info) : QString();
        const QString ip = info.ip;
        runOnUiThread([guard, running, text, ip, error] {
            if (!guard) return;
            guard->m_exitLookupInFlight = false;
            if (guard->m_exitIpRefreshBtn) guard->m_exitIpRefreshBtn->setEnabled(true);
            if (guard->m_homeExitIpRefreshBtn) guard->m_homeExitIpRefreshBtn->setEnabled(true);
            if (guard->runningSnapshot() == running) {
                if (!text.isEmpty()) running->runningCountryInfo = text;
                if (!ip.isEmpty()) running->runningExitIp = ip;
                guard->refresh_status();
            } else {
                guard->refreshModernUi();
            }
            if (text.isEmpty() && ip.isEmpty() && !error.isEmpty()) {
                QToolTip::showText(QCursor::pos(), MainWindow::tr("Exit IP lookup failed: %1").arg(error));
            }
        });
    });
}
