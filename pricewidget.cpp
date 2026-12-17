#include "pricewidget.h"
#include "chartwindow.h"
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMap>
#include <QNetworkRequest>
#include <QPair>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QSettings>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

PriceWidget::PriceWidget(QWidget *parent) : QWidget(parent), m_dragging(false) {

  m_networkManager = new QNetworkAccessManager(this);

  initAssets();
  initUI();

  // Set up timer for periodic refreshes (every 3 minutes)
  m_refreshTimer = new QTimer(this);
  connect(m_refreshTimer, &QTimer::timeout, this, &PriceWidget::refreshData);
  m_refreshTimer->start(180000); // 180,000 ms = 3 minutes

  // Initial positioning
  adjustSize();
  alignToTopRight();

  // Position the settings overlay after layout is resolved
  QTimer::singleShot(0, this, [this]() {
    if (m_settingsOverlay && m_settingsOverlay->parentWidget()) {
      m_settingsOverlay->setGeometry(m_settingsOverlay->parentWidget()->rect());
    }
  });

  // Trigger initial fetch
  refreshData();
}

PriceWidget::~PriceWidget() {
  // Parent handles deletion of children
}

void PriceWidget::initAssets() {
  // Add the user's requested instruments
  m_assets.append({"BTC/PLN", "BTC-PLN", false});
  m_assets.append({"BTC/USD", "BTC-USD", false});
  m_assets.append({"USD/PLN", "USDPLN=X", false});
  m_assets.append({"EUR/PLN", "EURPLN=X", false});
  m_assets.append({"Ropa Brent/USD", "BZ=F", false});
  m_assets.append(
      {"Złoto 1g/PLN", "", true}); // Special handle for NBP Gold API
  m_assets.append({"ETH/PLN", "ETH-PLN", false});
  m_assets.append({"NASDAQ/USD", "^IXIC", false});
  m_assets.append({"SP500/USD", "^GSPC", false});
}

void PriceWidget::initUI() {
  // Load saved settings
  QSettings appSettings("NakladkaFinansowa", "NakladkaFinansowa");
  double savedOpacity = appSettings.value("opacity", 0.93).toDouble();
  setWindowOpacity(savedOpacity);
  m_fontSize = appSettings.value("fontSize", 11).toInt();
  m_stayOnTopMode =
      static_cast<StayOnTopMode>(appSettings.value("stayOnTopMode", 1).toInt());

  // Configure window properties: Frameless, visible on taskbar, minimizable,
  // stays on top (conditional)
  setWindowTitle("Nakładka Finansowa");
  Qt::WindowFlags flags =
      Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint;
  if (m_stayOnTopMode != StayOnTop_None) {
    flags |= Qt::WindowStaysOnTopHint;
  }
  setWindowFlags(flags);
  setAttribute(Qt::WA_TranslucentBackground);

  // Main layout
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);

  // Glassmorphic container frame
  QFrame *container = new QFrame(this);
  container->setObjectName("container");
  mainLayout->addWidget(container);
  container->setStyleSheet(
      "#container {"
      "  background-color: rgba(18, 18, 22, 0.95);" // Dark carbon style
      "  border: none;"                             // Bez obramowania
      "  border-radius: 12px;"                      // Soft rounded corners
      "}");

  QVBoxLayout *containerLayout = new QVBoxLayout(container);
  containerLayout->setContentsMargins(14, 14, 14, 14);
  containerLayout->setSpacing(8);

  // Header layout
  QHBoxLayout *headerLayout = new QHBoxLayout();
  headerLayout->setContentsMargins(0, 0, 0, 0);
  headerLayout->setSpacing(4);

  QLabel *titleLabel = new QLabel("Nakładka Finansowa", this);
  titleLabel->setStyleSheet("color: #FFFFFF;"
                            "font-size: 11px;"
                            "font-weight: 700;"
                            "letter-spacing: 0.5px;");
  headerLayout->addWidget(titleLabel);

  // Time label next to name
  m_timeLabel = new QLabel("--:--:--", this);
  m_timeLabel->setStyleSheet("color: rgba(255, 255, 255, 0.45);"
                             "font-size: 10px;"
                             "font-weight: 400;"
                             "margin-left: 4px;");
  headerLayout->addWidget(m_timeLabel);

  headerLayout->addStretch();


  // Pin Button (📌)
  m_pinBtn = new QPushButton("📌", this);
  m_pinBtn->setObjectName("pinBtn");
  m_pinBtn->setCursor(Qt::PointingHandCursor);
  m_pinBtn->setFixedSize(20, 20);
  updatePinButtonState();
  connect(m_pinBtn, &QPushButton::clicked, this, &PriceWidget::toggleStayOnTop);
  headerLayout->addWidget(m_pinBtn);

  // Refresh Button (↻)
  QPushButton *refreshBtn = new QPushButton("↻", this);
  refreshBtn->setObjectName("refreshBtn");
  refreshBtn->setToolTip("Odśwież teraz");
  refreshBtn->setCursor(Qt::PointingHandCursor);
  refreshBtn->setFixedSize(20, 20);
  refreshBtn->setStyleSheet("QPushButton {"
                            "  background: transparent;"
                            "  color: rgba(255, 255, 255, 0.5);"
                            "  border: none;"
                            "  font-size: 14px;"
                            "  padding: 0;"
                            "}"
                            "QPushButton:hover {"
                            "  color: #FFFFFF;"
                            "}");
  connect(refreshBtn, &QPushButton::clicked, this, &PriceWidget::refreshData);
  headerLayout->addWidget(refreshBtn);

  // Settings gear button
  m_settingsBtn = new QPushButton("⚙", this);
  m_settingsBtn->setObjectName("settingsBtn");
  m_settingsBtn->setToolTip("Ustawienia");
  m_settingsBtn->setCursor(Qt::PointingHandCursor);
  m_settingsBtn->setFixedSize(20, 20);
  m_settingsBtn->setStyleSheet("QPushButton {"
                               "  background: transparent;"
                               "  color: rgba(255, 255, 255, 0.5);"
                               "  border: none;"
                               "  font-size: 14px;"
                               "  padding: 0;"
                               "}"
                               "QPushButton:hover {"
                               "  color: #FFFFFF;"
                               "}");
  connect(m_settingsBtn, &QPushButton::clicked, this,
          &PriceWidget::onSettingsClicked);
  headerLayout->addWidget(m_settingsBtn);

  // Minimize button (—)
  QPushButton *minBtn = new QPushButton("—", this);
  minBtn->setObjectName("minBtn");
  minBtn->setToolTip("Minimalizuj");
  minBtn->setCursor(Qt::PointingHandCursor);
  minBtn->setFixedSize(20, 20);
  minBtn->setStyleSheet("QPushButton {"
                        "  background: transparent;"
                        "  color: rgba(255, 255, 255, 0.5);"
                        "  border: none;"
                        "  font-size: 12px;"
                        "  font-weight: bold;"
                        "  padding: 0;"
                        "}"
                        "QPushButton:hover {"
                        "  color: #FFFFFF;"
                        "}");
  connect(minBtn, &QPushButton::clicked, this, &PriceWidget::showMinimized);
  headerLayout->addWidget(minBtn);

  // Close button (X)
  QPushButton *closeBtn = new QPushButton("✕", this);
  closeBtn->setObjectName("closeBtn");
  closeBtn->setToolTip("Zamknij");
  closeBtn->setCursor(Qt::PointingHandCursor);
  closeBtn->setFixedSize(20, 20);
  closeBtn->setStyleSheet("QPushButton {"
                          "  background: transparent;"
                          "  color: rgba(255, 255, 255, 0.5);"
                          "  border: none;"
                          "  font-size: 12px;"
                          "  font-weight: bold;"
                          "  padding: 0;"
                          "}"
                          "QPushButton:hover {"
                          "  color: #FF1744;"
                          "}");
  connect(closeBtn, &QPushButton::clicked, this, [this]() {
    close();
    QCoreApplication::quit();
  });
  headerLayout->addWidget(closeBtn);

  containerLayout->addLayout(headerLayout);

  // Divider line
  QFrame *divider1 = new QFrame(this);
  divider1->setFrameShape(QFrame::HLine);
  divider1->setStyleSheet("background-color: rgba(255, 255, 255, 0.08); "
                          "max-height: 1px; border: none;");
  containerLayout->addWidget(divider1);

  // Price grid - always visible
  QGridLayout *gridLayout = new QGridLayout();
  gridLayout->setSpacing(8);
  gridLayout->setContentsMargins(0, 4, 0, 4);

  for (int i = 0; i < m_assets.size(); ++i) {
    AssetItem &asset = m_assets[i];

    asset.nameLabel = new ClickableLabel(asset.displayName, this);
    asset.nameLabel->setStyleSheet(QString("color: rgba(255, 255, 255, 0.95); "
                                           "font-weight: 600; font-size: %1px;")
                                       .arg(m_fontSize));
    asset.nameLabel->setCursor(Qt::PointingHandCursor);
    asset.nameLabel->setToolTip("Kliknij, aby otworzyć wykres");

    asset.priceLabel = new ClickableLabel("Pobieranie...", this);
    asset.priceLabel->setStyleSheet(
        QString("color: #FFFFFF; font-weight: 500; font-size: %1px;")
            .arg(m_fontSize));
    asset.priceLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    asset.priceLabel->setCursor(Qt::PointingHandCursor);
    asset.priceLabel->setToolTip("Kliknij, aby otworzyć wykres");

    asset.changeLabel = new QLabel("", this);
    asset.changeLabel->setStyleSheet(
        QString("color: rgba(255, 255, 255, 0.4); font-weight: 600; font-size: "
                "%1px;")
            .arg(m_fontSize - 1));
    asset.changeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    connect(asset.nameLabel, &ClickableLabel::clicked, this,
            [this, i]() { openChartForAsset(i); });
    connect(asset.priceLabel, &ClickableLabel::clicked, this,
            [this, i]() { openChartForAsset(i); });

    gridLayout->addWidget(asset.nameLabel, i, 0);
    gridLayout->addWidget(asset.priceLabel, i, 1);
    gridLayout->addWidget(asset.changeLabel, i, 2);
  }
  containerLayout->addLayout(gridLayout);

  // ── Settings Overlay ────────────────────────────────────────────────────
  // Shown on top of the container (price list visible behind) when settings is
  // open
  m_settingsOverlay = new QFrame(container);
  m_settingsOverlay->setObjectName("settingsOverlay");
  m_settingsOverlay->setStyleSheet("#settingsOverlay {"
                                   "  background-color: rgba(12, 12, 16, 0.95);"
                                   "  border-radius: 8px;"
                                   "}");
  m_settingsOverlay->hide();

  QVBoxLayout *settingsLayout = new QVBoxLayout(m_settingsOverlay);
  settingsLayout->setContentsMargins(12, 12, 12, 12);
  settingsLayout->setSpacing(14);

  // Nagłówek ustawień z tytułem i przyciskiem zamknięcia
  QHBoxLayout *settingsHeader = new QHBoxLayout();
  settingsHeader->setContentsMargins(0, 0, 0, 0);

  QLabel *settingsTitle = new QLabel("USTAWIENIA", m_settingsOverlay);
  settingsTitle->setStyleSheet("color: rgba(255, 255, 255, 0.5);"
                               "font-size: 10px;"
                               "font-weight: 700;"
                               "letter-spacing: 1.5px;");
  settingsHeader->addWidget(settingsTitle);

  settingsHeader->addStretch();

  QPushButton *closeSettingsBtn = new QPushButton("✕", m_settingsOverlay);
  closeSettingsBtn->setCursor(Qt::PointingHandCursor);
  closeSettingsBtn->setToolTip("Zamknij ustawienia (Esc)");
  closeSettingsBtn->setFixedSize(22, 22);
  closeSettingsBtn->setStyleSheet(
      "QPushButton {"
      "  background: rgba(255, 255, 255, 0.08);"
      "  color: rgba(255, 255, 255, 0.7);"
      "  border: 1px solid rgba(255, 255, 255, 0.15);"
      "  border-radius: 4px;"
      "  font-size: 11px;"
      "  font-weight: bold;"
      "  padding: 0;"
      "}"
      "QPushButton:hover {"
      "  background: #FF1744;"
      "  color: #FFFFFF;"
      "  border-color: #FF1744;"
      "}");
  connect(closeSettingsBtn, &QPushButton::clicked, this,
          &PriceWidget::onSettingsClicked);
  settingsHeader->addWidget(closeSettingsBtn);

  settingsLayout->addLayout(settingsHeader);

  // Transparency (opacity) slider
  {
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(8);

    QLabel *lbl = new QLabel("Przezroczystość:", m_settingsOverlay);
    lbl->setStyleSheet(
        "color: rgba(255,255,255,0.85); font-size: 11px; font-weight: 500;");
    row->addWidget(lbl);

    // Slider: 0 = brak przezroczystości (w pełni widoczny), 95 = prawie
    // niewidoczny
    int initTransVal = qRound((1.0 - savedOpacity) * 100.0);
    initTransVal = qBound(0, initTransVal, 95);

    QSlider *sl = new QSlider(Qt::Horizontal, m_settingsOverlay);
    sl->setRange(0, 95);
    sl->setValue(initTransVal);
    sl->setStyleSheet(
        "QSlider::groove:horizontal {"
        "  border: none; height: 4px;"
        "  background: rgba(255,255,255,0.15); border-radius: 2px;"
        "}"
        "QSlider::handle:horizontal {"
        "  background: #00E676; width: 12px; height: 12px;"
        "  margin: -4px 0; border-radius: 6px;"
        "}"
        "QSlider::handle:horizontal:hover { background: #00FF87; }");
    row->addWidget(sl, 1);

    QLabel *valLbl =
        new QLabel(QString::number(initTransVal) + "%", m_settingsOverlay);
    valLbl->setStyleSheet(
        "color: #00E676; font-size: 10px; font-weight: 700; min-width: 32px;");
    valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row->addWidget(valLbl);

    settingsLayout->addLayout(row);

    connect(sl, &QSlider::valueChanged, this, [this, valLbl](int val) {
      double op = 1.0 - val / 100.0;
      setWindowOpacity(op);
      valLbl->setText(QString::number(val) + "%");
      QSettings s("NakladkaFinansowa", "NakladkaFinansowa");
      s.setValue("opacity", op);
    });
  }

  // Font size slider
  {
    QHBoxLayout *row = new QHBoxLayout();
    row->setSpacing(8);

    QLabel *lbl = new QLabel("Rozmiar tekstu:", m_settingsOverlay);
    lbl->setStyleSheet(
        "color: rgba(255,255,255,0.85); font-size: 11px; font-weight: 500;");
    row->addWidget(lbl);

    QSlider *sl = new QSlider(Qt::Horizontal, m_settingsOverlay);
    sl->setRange(8, 16);
    sl->setValue(m_fontSize);
    sl->setStyleSheet(
        "QSlider::groove:horizontal {"
        "  border: none; height: 4px;"
        "  background: rgba(255,255,255,0.15); border-radius: 2px;"
        "}"
        "QSlider::handle:horizontal {"
        "  background: #00E676; width: 12px; height: 12px;"
        "  margin: -4px 0; border-radius: 6px;"
        "}"
        "QSlider::handle:horizontal:hover { background: #00FF87; }");
    row->addWidget(sl, 1);

    QLabel *valLbl =
        new QLabel(QString::number(m_fontSize) + "px", m_settingsOverlay);
    valLbl->setStyleSheet(
        "color: #00E676; font-size: 10px; font-weight: 700; min-width: 32px;");
    valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row->addWidget(valLbl);

    settingsLayout->addLayout(row);

    connect(sl, &QSlider::valueChanged, this, [this, valLbl](int val) {
      updateFontSize(val);
      valLbl->setText(QString::number(val) + "px");
      QSettings s("NakladkaFinansowa", "NakladkaFinansowa");
      s.setValue("fontSize", val);
    });
  }

  // Autostart checkbox
  {
    QCheckBox *cb =
        new QCheckBox("Uruchamiaj przy starcie systemu", m_settingsOverlay);
    cb->setStyleSheet(
        "QCheckBox { color: rgba(255,255,255,0.85); font-size: 11px; spacing: "
        "8px; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid "
        "rgba(255,255,255,0.2);"
        "  border-radius: 3px; background: rgba(255,255,255,0.05); }"
        "QCheckBox::indicator:hover { border-color: rgba(255,255,255,0.4); }"
        "QCheckBox::indicator:checked { background: #00E676; border-color: "
        "#00E676; }");
#ifdef Q_OS_WIN
    QSettings registry(
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        QSettings::NativeFormat);
    cb->setChecked(registry.contains("NakladkaFinansowa"));
#endif
    connect(cb, &QCheckBox::toggled, this, [](bool checked) {
#ifdef Q_OS_WIN
      QSettings registry(
          "HKEY_CURRENT_"
          "USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
          QSettings::NativeFormat);
      if (checked) {
        QString appPath =
            QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        registry.setValue("NakladkaFinansowa", "\"" + appPath + "\"");
      } else {
        registry.remove("NakladkaFinansowa");
      }
#endif
    });
    settingsLayout->addWidget(cb);
  }

  settingsLayout->addStretch();

  // Wyraźny przycisk "Gotowe" na dole panelu ustawień
  QPushButton *doneSettingsBtn = new QPushButton("Gotowe", m_settingsOverlay);
  doneSettingsBtn->setCursor(Qt::PointingHandCursor);
  doneSettingsBtn->setToolTip("Zamknij ustawienia");
  doneSettingsBtn->setFixedHeight(32);
  doneSettingsBtn->setStyleSheet("QPushButton {"
                                 "  background-color: #00E676;"
                                 "  color: #121216;"
                                 "  font-size: 11px;"
                                 "  font-weight: 700;"
                                 "  border: none;"
                                 "  border-radius: 6px;"
                                 "}"
                                 "QPushButton:hover {"
                                 "  background-color: #00FF87;"
                                 "}"
                                 "QPushButton:pressed {"
                                 "  background-color: #00C853;"
                                 "}");
  connect(doneSettingsBtn, &QPushButton::clicked, this,
          &PriceWidget::onSettingsClicked);
  settingsLayout->addWidget(doneSettingsBtn);

  // Timer to check foreground window state and disable stay-on-top when games
  // run
  QTimer *fgTimer = new QTimer(this);
  connect(fgTimer, &QTimer::timeout, this, &PriceWidget::checkForegroundWindow);
  fgTimer->start(1000);

    setFixedWidth(340);
}

void PriceWidget::alignToTopRight() {
  QScreen *screen = QGuiApplication::primaryScreen();
  if (screen) {
    QRect screenGeom = screen->geometry();
    int margin = 20;
    int x = screenGeom.right() - width() - margin;
    int y = screenGeom.top() + margin;
    move(x, y);
  }
}

void PriceWidget::refreshData() {
  // List of Yahoo tickers to fetch (each fetched via its own v8/finance/chart
  // request)
  QStringList tickers = {"BTC-USD", "ETH-USD", "USDPLN=X", "EURPLN=X",
                         "BZ=F",    "^IXIC",   "^GSPC"};

  for (const QString &ticker : tickers) {
    QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/"
                     "%1?interval=1d&range=1d")
                 .arg(ticker));
    QNetworkRequest request(url);

    // Disable HTTP2 which can cause TLS/handshake failures on some Windows
    // systems
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setHeader(
        QNetworkRequest::UserAgentHeader,
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, "
        "like Gecko) Chrome/120.0.0.0 Safari/537.36");

    QNetworkReply *reply = m_networkManager->get(request);
    reply->setProperty("ticker", ticker);

    connect(reply, &QNetworkReply::finished, this,
            [this, reply]() { onYahooFinished(reply); });
  }

  // 2. Query NBP API for Gold prices (last 2 days to compute day-to-day
  // percentage change)
  QUrl nbpUrl("https://api.nbp.pl/api/cenyzlota/last/2?format=json");
  QNetworkRequest nbpRequest(nbpUrl);
  nbpRequest.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

  QNetworkReply *nbpReply = m_networkManager->get(nbpRequest);
  connect(nbpReply, &QNetworkReply::finished, this,
          [this, nbpReply]() { onNbpGoldFinished(nbpReply); });
}

void PriceWidget::onYahooFinished(QNetworkReply *reply) {
  reply->deleteLater();

  QString ticker = reply->property("ticker").toString();
  if (ticker.isEmpty())
    return;

  if (reply->error() != QNetworkReply::NoError) {
    qDebug() << "Yahoo API Error for ticker" << ticker << ":"
             << reply->errorString();

    // Mark failed assets to display "Błąd" instead of "Pobieranie..."
    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.yahooTicker == ticker) {
        asset.displayPrice = "Błąd";
        asset.displayChange = "";
      }
    }

    // Force refresh UI to show "Błąd"
    recalculateAssets();
    return;
  }

  QByteArray responseData = reply->readAll();
  QJsonDocument doc = QJsonDocument::fromJson(responseData);
  if (doc.isNull()) {
    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.yahooTicker == ticker) {
        asset.displayPrice = "Błąd JSON";
        asset.displayChange = "";
      }
    }
    recalculateAssets();
    return;
  }

  QJsonObject root = doc.object();
  QJsonObject chart = root["chart"].toObject();
  QJsonArray resultList = chart["result"].toArray();

  if (resultList.isEmpty()) {
    QString errMsg = "Brak danych";
    if (chart.contains("error")) {
      QJsonObject errorObj = chart["error"].toObject();
      if (errorObj.contains("description")) {
        errMsg = errorObj["description"].toString();
      }
    }
    qDebug() << "Yahoo JSON error for" << ticker << ":" << errMsg;

    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.yahooTicker == ticker) {
        asset.displayPrice = "Błąd API";
        asset.displayChange = "";
      }
    }
    recalculateAssets();
    return;
  }

  QJsonObject result = resultList[0].toObject();
  QJsonObject meta = result["meta"].toObject();

  double price = meta["regularMarketPrice"].toDouble();
  double prevClose = meta["chartPreviousClose"].toDouble();
  if (prevClose <= 0.0) {
    prevClose = meta["previousClose"].toDouble();
  }

  double changePercent = 0.0;
  if (prevClose > 0.0) {
    changePercent = ((price - prevClose) / prevClose) * 100.0;
  }

  if (price > 0.0) {
    m_latestQuotes[ticker] = qMakePair(price, changePercent);
    recalculateAssets();
  } else {
    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.yahooTicker == ticker) {
        asset.displayPrice = "Brak ceny";
        asset.displayChange = "";
      }
    }
    recalculateAssets();
  }
}

void PriceWidget::recalculateAssets() {
  double usdPln = m_latestQuotes.contains("USDPLN=X")
                      ? m_latestQuotes["USDPLN=X"].first
                      : 0.0;
  double btcUsd = m_latestQuotes.contains("BTC-USD")
                      ? m_latestQuotes["BTC-USD"].first
                      : 0.0;
  double ethUsd = m_latestQuotes.contains("ETH-USD")
                      ? m_latestQuotes["ETH-USD"].first
                      : 0.0;

  for (int i = 0; i < m_assets.size(); ++i) {
    AssetItem &asset = m_assets[i];
    if (asset.isNbpGold)
      continue;

    double price = 0.0;
    double changePercent = 0.0;
    bool found = false;

    // Use direct ticker quote if available in our cache
    if (m_latestQuotes.contains(asset.yahooTicker) &&
        m_latestQuotes[asset.yahooTicker].first > 0.0) {
      price = m_latestQuotes[asset.yahooTicker].first;
      changePercent = m_latestQuotes[asset.yahooTicker].second;
      found = true;
    }

    // Fallback calculations using USD conversion if direct PLN assets are
    // missing or lag
    if (!found && usdPln > 0.0) {
      if (asset.displayName == "BTC/PLN" && btcUsd > 0.0) {
        price = btcUsd * usdPln;
        if (m_latestQuotes.contains("BTC-USD"))
          changePercent = m_latestQuotes["BTC-USD"].second;
        found = true;
      } else if (asset.displayName == "ETH/PLN" && ethUsd > 0.0) {
        price = ethUsd * usdPln;
        if (m_latestQuotes.contains("ETH-USD"))
          changePercent = m_latestQuotes["ETH-USD"].second;
        found = true;
      }
    }

    if (found) {
      asset.price = price;
      asset.changePercent = changePercent;

      // Format price string based on the instrument type
      if (asset.yahooTicker == "USDPLN=X" || asset.yahooTicker == "EURPLN=X") {
        asset.displayPrice = QString::number(price, 'f', 4) + " zł";
      } else if (asset.displayName.contains("BTC") ||
                 asset.displayName.contains("ETH")) {
        asset.displayPrice = QString::number(price, 'f', 2) +
                             (asset.displayName.contains("PLN") ? " zł" : " $");
      } else if (asset.yahooTicker == "BZ=F") {
        asset.displayPrice = QString::number(price, 'f', 2) + " $";
      } else if (asset.yahooTicker.startsWith("^")) {
        asset.displayPrice = QString::number(price, 'f', 2) + " pkt";
      } else {
        asset.displayPrice = QString::number(price, 'f', 2);
      }

      QString sign = (changePercent >= 0.0) ? "+" : "";
      asset.displayChange = sign + QString::number(changePercent, 'f', 2) + "%";
    }
  }

  updateUI();
}

void PriceWidget::onNbpGoldFinished(QNetworkReply *reply) {
  reply->deleteLater();

  if (reply->error() != QNetworkReply::NoError) {
    qDebug() << "NBP API Error:" << reply->errorString();
    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.isNbpGold) {
        asset.displayPrice = "Błąd";
        asset.displayChange = "";
      }
    }
    updateUI();
    return;
  }

  QByteArray responseData = reply->readAll();
  QJsonDocument doc = QJsonDocument::fromJson(responseData);
  if (doc.isNull() || !doc.isArray())
    return;

  QJsonArray dataArray = doc.array();
  double currentGoldPrice = 0.0;
  double changePercent = 0.0;

  if (dataArray.size() >= 2) {
    double prevPrice = dataArray[0].toObject()["cena"].toDouble();
    currentGoldPrice = dataArray[1].toObject()["cena"].toDouble();
    if (prevPrice > 0.0) {
      changePercent = ((currentGoldPrice - prevPrice) / prevPrice) * 100.0;
    }
  } else if (dataArray.size() == 1) {
    currentGoldPrice = dataArray[0].toObject()["cena"].toDouble();
  }

  if (currentGoldPrice > 0.0) {
    for (int i = 0; i < m_assets.size(); ++i) {
      AssetItem &asset = m_assets[i];
      if (asset.isNbpGold) {
        asset.price = currentGoldPrice;
        asset.changePercent = changePercent;
        asset.displayPrice = QString::number(currentGoldPrice, 'f', 2) + " zł";

        QString sign = (changePercent >= 0.0) ? "+" : "";
        asset.displayChange =
            sign + QString::number(changePercent, 'f', 2) + "%";
        break;
      }
    }
  }

  updateUI();
}

void PriceWidget::updateUI() {
  for (int i = 0; i < m_assets.size(); ++i) {
    AssetItem &asset = m_assets[i];

    asset.priceLabel->setText(asset.displayPrice);

    // Visual indicator colors based on market movement (Green up, Red down)
    QString arrow;
    if (asset.changePercent > 0.001) {
      arrow = "▲ ";
      asset.changeLabel->setStyleSheet(
          QString("color: #00E676; font-size: %1px; font-weight: 600;")
              .arg(m_fontSize - 1)); // Emerald green
    } else if (asset.changePercent < -0.001) {
      arrow = "▼ ";
      asset.changeLabel->setStyleSheet(
          QString("color: #FF1744; font-size: %1px; font-weight: 600;")
              .arg(m_fontSize - 1)); // Coral rose
    } else {
      arrow = "  ";
      asset.changeLabel->setStyleSheet(
          QString("color: rgba(255, 255, 255, 0.4); font-size: %1px; "
                  "font-weight: 600;")
              .arg(m_fontSize - 1)); // Neutral grey
    }

    if (asset.displayChange != "---") {
      asset.changeLabel->setText(arrow + asset.displayChange);
    } else {
      asset.changeLabel->setText("---");
    }
  }

  // Refresh timestamp header label
  if (m_timeLabel) {
    QDateTime now = QDateTime::currentDateTime();
    m_timeLabel->setText(now.toString("hh:mm:ss"));
  }
}

// Mouse dragging implementations for moving the window
void PriceWidget::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    m_dragging = true;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    m_dragPosition =
        event->globalPosition().toPoint() - frameGeometry().topLeft();
#else
    m_dragPosition = event->globalPos() - frameGeometry().topLeft();
#endif
    event->accept();
  }
}

void PriceWidget::mouseMoveEvent(QMouseEvent *event) {
  if (m_dragging && (event->buttons() & Qt::LeftButton)) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    move(event->globalPosition().toPoint() - m_dragPosition);
#else
    move(event->globalPos() - m_dragPosition);
#endif
    event->accept();
  }
}

void PriceWidget::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    m_dragging = false;
    event->accept();
  }
}

// Interactive Right-Click context menu
void PriceWidget::contextMenuEvent(QContextMenuEvent *event) {
  QMenu menu(this);
  menu.setStyleSheet("QMenu {"
                     "  background-color: rgb(30, 30, 35);"
                     "  color: #FFFFFF;"
                     "  border: 1px solid rgba(255, 255, 255, 0.1);"
                     "  border-radius: 6px;"
                     "  padding: 4px;"
                     "}"
                     "QMenu::item {"
                     "  padding: 6px 20px;"
                     "  border-radius: 4px;"
                     "}"
                     "QMenu::item:selected {"
                     "  background-color: rgba(255, 255, 255, 0.08);"
                     "}");

    QAction *refreshAct = menu.addAction("Odśwież");
    QMenu *opacitySub = menu.addMenu("Przezroczystość");
    
    QAction *op100 = opacitySub->addAction("100% krycia");
    QAction *op85 = opacitySub->addAction("85% (Zalecane)");
    QAction *op70 = opacitySub->addAction("70%");
    QAction *op50 = opacitySub->addAction("50%");

  QAction *closeAct = menu.addAction("Zamknij");

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  QAction *selected = menu.exec(event->globalPos());
#else
  QAction *selected = menu.exec(event->globalPos());
#endif

    if (selected == refreshAct) {
        refreshData();
    } else if (selected == op100) {
        setWindowOpacity(1.0);
    } else if (selected == op85) {
        setWindowOpacity(0.85);
    } else if (selected == op70) {
        setWindowOpacity(0.70);
    } else if (selected == op50) {
        setWindowOpacity(0.50);
    } else if (selected == closeAct) {
        close();
        QCoreApplication::quit();
    }
}

void PriceWidget::onSettingsClicked() {
  if (m_settingsOverlay->isVisible()) {
    m_settingsOverlay->hide();
    m_settingsBtn->setText("⚙");
    m_settingsBtn->setToolTip("Ustawienia");
  } else {
    // Cover the entire container
    QWidget *parent = m_settingsOverlay->parentWidget();
    if (parent)
      m_settingsOverlay->setGeometry(parent->rect());
    m_settingsOverlay->raise();
    m_settingsOverlay->show();
    m_settingsOverlay->setFocus();
    m_settingsBtn->setText("←");
    m_settingsBtn->setToolTip("Powrót");
  }
}

void PriceWidget::keyPressEvent(QKeyEvent *event) {
  if (event->key() == Qt::Key_Escape && m_settingsOverlay &&
      m_settingsOverlay->isVisible()) {
    onSettingsClicked();
    event->accept();
    return;
  }
  QWidget::keyPressEvent(event);
}

void PriceWidget::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);
  if (m_settingsOverlay && m_settingsOverlay->parentWidget() &&
      m_settingsOverlay->isVisible()) {
    m_settingsOverlay->setGeometry(m_settingsOverlay->parentWidget()->rect());
  }
}

void PriceWidget::updateFontSize(int size) {
  m_fontSize = size;
  for (int i = 0; i < m_assets.size(); ++i) {
    AssetItem &asset = m_assets[i];
    if (asset.nameLabel) {
      asset.nameLabel->setStyleSheet(
          QString("color: rgba(255, 255, 255, 0.95); font-weight: 600; "
                  "font-size: %1px;")
              .arg(size));
    }
    if (asset.priceLabel) {
      asset.priceLabel->setStyleSheet(
          QString("color: #FFFFFF; font-weight: 500; font-size: %1px;")
              .arg(size));
    }
  }
  updateUI(); // refresh changeLabel style sheets
  adjustSize();
}

void PriceWidget::openChartForAsset(int index) {
  if (index < 0 || index >= m_assets.size())
    return;
  const AssetItem &asset = m_assets[index];

  ChartWindow *chartWin = new ChartWindow(asset.displayName, asset.yahooTicker,
                                          asset.isNbpGold, nullptr);
  chartWin->setAttribute(Qt::WA_DeleteOnClose);
  chartWin->setWindowFlags(Qt::Dialog | Qt::WindowStaysOnTopHint);
  chartWin->show();
  chartWin->raise();
  chartWin->activateWindow();
#ifdef Q_OS_WIN
  HWND chartHwnd = (HWND)chartWin->winId();
  SetWindowPos(chartHwnd, HWND_TOPMOST, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
  SetForegroundWindow(chartHwnd);
#endif
}

void PriceWidget::checkForegroundWindow() {
#ifdef Q_OS_WIN
  HWND ourHwnd = (HWND)winId();
  if (m_stayOnTopMode == StayOnTop_None) {
    SetWindowPos(ourHwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return;
  }

  if (m_stayOnTopMode == StayOnTop_Always) {
    SetWindowPos(ourHwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return;
  }

  // StayOnTop_Smart: hide when active window is fullscreen
  HWND fg = GetForegroundWindow();
  if (fg) {
    // If the active window belongs to our own app (e.g. chart window, settings,
    // menu), we keep the stays-on-top status active.
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    DWORD ourPid = GetCurrentProcessId();
    if (fgPid == ourPid) {
      return;
    }

    RECT fgRect;
    if (GetWindowRect(fg, &fgRect)) {
      int fgWidth = fgRect.right - fgRect.left;
      int fgHeight = fgRect.bottom - fgRect.top;

      int screenWidth = GetSystemMetrics(SM_CXSCREEN);
      int screenHeight = GetSystemMetrics(SM_CYSCREEN);

      // If active window is fullscreen (covers screen size), remove TOPMOST.
      // Otherwise, restore it.
      bool isFullscreen = (fgWidth >= screenWidth && fgHeight >= screenHeight);

      if (isFullscreen) {
        SetWindowPos(ourHwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
      } else {
        SetWindowPos(ourHwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
      }
    }
  }
#endif
}

void PriceWidget::toggleStayOnTop() {
  int nextMode = (static_cast<int>(m_stayOnTopMode) + 1) % 3;
  m_stayOnTopMode = static_cast<StayOnTopMode>(nextMode);

  QSettings appSettings("NakladkaFinansowa", "NakladkaFinansowa");
  appSettings.setValue("stayOnTopMode", static_cast<int>(m_stayOnTopMode));

  updatePinButtonState();

  QPoint pos = this->pos();
  Qt::WindowFlags flags = windowFlags();
  if (m_stayOnTopMode != StayOnTop_None) {
    flags |= Qt::WindowStaysOnTopHint;
  } else {
    flags &= ~Qt::WindowStaysOnTopHint;
  }
  setWindowFlags(flags);
  show();
  move(pos);
}

void PriceWidget::updatePinButtonState() {
  if (m_stayOnTopMode == StayOnTop_Always) {
    m_pinBtn->setText("●");
    m_pinBtn->setStyleSheet("QPushButton {"
                            "  background: transparent;"
                            "  color: #00E676;" // Green accent
                            "  border: none;"
                            "  font-size: 14px;"
                            "  padding: 0;"
                            "}"
                            "QPushButton:hover {"
                            "  color: #00FF87;"
                            "}");
    m_pinBtn->setToolTip("Zawsze na wierzchu");
  } else if (m_stayOnTopMode == StayOnTop_Smart) {
    m_pinBtn->setText("○");
    m_pinBtn->setStyleSheet("QPushButton {"
                            "  background: transparent;"
                            "  color: #00E676;" // Green accent
                            "  border: none;"
                            "  font-size: 14px;"
                            "  padding: 0;"
                            "}"
                            "QPushButton:hover {"
                            "  color: #00FF87;"
                            "}");
    m_pinBtn->setToolTip("Na wierzchu (ukrywaj w pełnym ekranie)");
  } else {
    m_pinBtn->setText("○");
    m_pinBtn->setStyleSheet("QPushButton {"
                            "  background: transparent;"
                            "  color: rgba(255, 255, 255, 0.4);" // Dimmed
                            "  border: none;"
                            "  font-size: 14px;"
                            "  padding: 0;"
                            "}"
                            "QPushButton:hover {"
                            "  color: #FFFFFF;"
                            "}");
    m_pinBtn->setToolTip("Standardowe okno");
  }
}

