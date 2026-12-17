#include "chartwindow.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QMouseEvent>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QButtonGroup>
#include <QFrame>
#include <QDebug>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QScreen>
#include <QGuiApplication>
#include <QtMath>

// ─────────────────────────────────────────────────────────────────────────────
// ChartCanvas Implementation
// ─────────────────────────────────────────────────────────────────────────────

ChartCanvas::ChartCanvas(QWidget *parent)
    : QWidget(parent), m_loading(true), m_error(false), m_hoveredIndex(-1),
      m_isSelecting(false), m_selectStartIndex(-1), m_selectEndIndex(-1),
      m_animProgress(1.0) {
    setMouseTracking(true);

    m_animTimer = new QTimer(this);
    m_animTimer->setInterval(12); // ~80fps
    connect(m_animTimer, &QTimer::timeout, this, &ChartCanvas::tickAnimation);
}

void ChartCanvas::tickAnimation() {
    m_animProgress += 0.025; // reaches 1.0 in ~25 ticks = 300ms
    if (m_animProgress >= 1.0) {
        m_animProgress = 1.0;
        m_animTimer->stop();
    }
    update();
}

void ChartCanvas::setData(const QVector<double> &prices, const QVector<QDateTime> &timestamps, const QString &displayName) {
    m_prices = prices;
    m_timestamps = timestamps;
    m_displayName = displayName;
    m_loading = false;
    m_error = false;

    m_hoveredIndex = -1;
    m_isSelecting = false;
    m_selectStartIndex = -1;
    m_selectEndIndex = -1;

    // Start draw animation
    m_animProgress = 0.0;
    m_animTimer->start();
    update();
}

void ChartCanvas::setLoading() {
    m_animTimer->stop();
    m_prices.clear();
    m_timestamps.clear();
    m_loading = true;
    m_error = false;
    update();
}

void ChartCanvas::setError(const QString &errorStr) {
    m_animTimer->stop();
    m_prices.clear();
    m_timestamps.clear();
    m_loading = false;
    m_error = true;
    m_errorString = errorStr;
    update();
}

int ChartCanvas::getIndexFromMouseX(int mouseX) {
    if (m_prices.isEmpty()) return -1;
    const int marginX = 58;
    int chartWidth = width() - marginX - 16;
    if (chartWidth <= 0) return -1;

    if (mouseX < marginX) return 0;
    if (mouseX > marginX + chartWidth) return m_prices.size() - 1;

    double relativeX = (double)(mouseX - marginX) / chartWidth;
    int index = qRound(relativeX * (m_prices.size() - 1));
    return qBound(0, index, m_prices.size() - 1);
}

void ChartCanvas::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        int idx = getIndexFromMouseX(event->position().x());
        if (idx != -1) {
            m_isSelecting = true;
            m_selectStartIndex = idx;
            m_selectEndIndex = idx;
            m_hoveredIndex = idx;
            update();
        }
    }
}

void ChartCanvas::mouseMoveEvent(QMouseEvent *event) {
    int idx = getIndexFromMouseX(event->position().x());
    if (idx != -1) {
        m_hoveredIndex = idx;
        if (m_isSelecting) {
            m_selectEndIndex = idx;
        }
        update();
    }
}

void ChartCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_isSelecting = false;
        if (m_selectStartIndex == m_selectEndIndex) {
            m_selectStartIndex = -1;
            m_selectEndIndex = -1;
        }
        update();
    }
}

void ChartCanvas::leaveEvent(QEvent *event) {
    Q_UNUSED(event);
    if (!m_isSelecting) {
        m_hoveredIndex = -1;
        update();
    }
}

void ChartCanvas::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // ── Background ────────────────────────────────────────────────────────────
    painter.fillRect(rect(), QColor(14, 14, 18));

    // ── Loading State ─────────────────────────────────────────────────────────
    if (m_loading) {
        painter.setPen(QColor(255, 255, 255, 160));
        painter.setFont(QFont("Segoe UI", 12));
        painter.drawText(rect(), Qt::AlignCenter, "Pobieranie danych…");
        return;
    }

    // ── Error State ───────────────────────────────────────────────────────────
    if (m_error) {
        painter.setPen(QColor(255, 23, 68, 220));
        painter.setFont(QFont("Segoe UI", 11, QFont::Bold));
        painter.drawText(rect(), Qt::AlignCenter, "Błąd pobierania wykresu:\n" + m_errorString);
        return;
    }

    // ── No Data ───────────────────────────────────────────────────────────────
    if (m_prices.isEmpty()) {
        painter.setPen(QColor(255, 255, 255, 120));
        painter.drawText(rect(), Qt::AlignCenter, "Brak danych wykresu.");
        return;
    }

    // ── Layout ────────────────────────────────────────────────────────────────
    const int marginX  = 58;
    const int marginY  = 44;
    const int marginR  = 16;
    const int marginB  = 32;
    const int chartW   = width()  - marginX - marginR;
    const int chartH   = height() - marginY - marginB;
    if (chartW <= 0 || chartH <= 0) return;

    // ── Price range ───────────────────────────────────────────────────────────
    double minP = m_prices[0], maxP = m_prices[0];
    for (double p : m_prices) {
        if (p < minP) minP = p;
        if (p > maxP) maxP = p;
    }
    double priceRange = maxP - minP;
    if (priceRange == 0.0) priceRange = 1.0;

    // 5% vertical padding so the line never touches the edges
    double pad = priceRange * 0.05;
    minP -= pad; maxP += pad;
    priceRange = maxP - minP;

    // ── Build visible point set (up to m_animProgress) ────────────────────────
    int visibleCount = qMax(2, qRound(m_prices.size() * m_animProgress));
    visibleCount = qMin(visibleCount, m_prices.size());

    auto priceToY = [&](double p) -> double {
        return marginY + chartH - ((p - minP) / priceRange) * chartH;
    };
    auto indexToX = [&](int i, int total) -> double {
        if (total <= 1) return marginX;
        return marginX + (double)i / (total - 1) * chartW;
    };

    // ── Color theme ───────────────────────────────────────────────────────────
    bool up = m_prices.last() >= m_prices.first();
    QColor lineColor   = up ? QColor(0, 230, 118)  : QColor(255, 58,  82);
    QColor glowColor   = up ? QColor(0, 230, 118, 60) : QColor(255, 58, 82, 60);
    QColor accentDim   = up ? QColor(0, 230, 118, 30) : QColor(255, 58, 82, 30);

    // Currency string
    QString cur = m_displayName.contains("USD") || m_displayName.contains("DOL") ? "$" : "zł";
    if (m_displayName.contains("NASDAQ") || m_displayName.contains("SP500") || m_displayName.contains("pkt")) cur = "pkt";

    // ── Grid ─────────────────────────────────────────────────────────────────
    {
        const int gridRows = 5;
        painter.setFont(QFont("Segoe UI", 8));

        for (int i = 0; i <= gridRows; ++i) {
            double frac = (double)i / gridRows;
            double y    = marginY + frac * chartH;
            double priceAtLine = maxP - frac * priceRange;

            // Horizontal grid line
            painter.setPen(QPen(QColor(255, 255, 255, i == gridRows ? 20 : 12), 1, Qt::SolidLine));
            painter.drawLine(QPointF(marginX, y), QPointF(marginX + chartW, y));

            // Y-axis price label
            painter.setPen(QColor(255, 255, 255, 90));
            QString label = (priceAtLine >= 1000)
                ? QString::number(priceAtLine, 'f', 0)
                : QString::number(priceAtLine, 'f', 2);
            painter.drawText(QRect(2, y - 9, marginX - 8, 18),
                             Qt::AlignRight | Qt::AlignVCenter, label);
        }

        // Vertical grid lines (every 25%)
        for (int i = 1; i < 4; ++i) {
            double x = marginX + (double)i / 4.0 * chartW;
            painter.setPen(QPen(QColor(255, 255, 255, 8), 1, Qt::SolidLine));
            painter.drawLine(QPointF(x, marginY), QPointF(x, marginY + chartH));
        }
    }

    // ── Build path ────────────────────────────────────────────────────────────
    QPolygonF pts;
    pts.reserve(visibleCount);
    for (int i = 0; i < visibleCount; ++i) {
        pts.append(QPointF(indexToX(i, m_prices.size()), priceToY(m_prices[i])));
    }

    QPainterPath linePath;
    linePath.moveTo(pts.first());
    for (int i = 1; i < pts.size(); ++i)
        linePath.lineTo(pts[i]);

    // ── Selection range ───────────────────────────────────────────────────────
    int selA = -1, selB = -1;
    if (m_selectStartIndex != -1 && m_selectEndIndex != -1) {
        selA = qMin(m_selectStartIndex, m_selectEndIndex);
        selB = qMax(m_selectStartIndex, m_selectEndIndex);

        double xA = indexToX(selA, m_prices.size());
        double xB = indexToX(selB, m_prices.size());

        // Semi-transparent fill
        QLinearGradient selGrad(0, marginY, 0, marginY + chartH);
        selGrad.setColorAt(0, QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 28));
        selGrad.setColorAt(1, QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 6));
        painter.fillRect(QRectF(xA, marginY, xB - xA, chartH), selGrad);

        // Border lines
        painter.setPen(QPen(QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 120), 1.5));
        painter.drawLine(QPointF(xA, marginY), QPointF(xA, marginY + chartH));
        painter.drawLine(QPointF(xB, marginY), QPointF(xB, marginY + chartH));
    }

    // ── Area fill (gradient under line) ───────────────────────────────────────
    {
        QPainterPath fillPath = linePath;
        fillPath.lineTo(pts.last().x(), marginY + chartH);
        fillPath.lineTo(pts.first().x(), marginY + chartH);
        fillPath.closeSubpath();

        QLinearGradient areaGrad(0, marginY, 0, marginY + chartH);
        areaGrad.setColorAt(0.0, QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 90));
        areaGrad.setColorAt(0.65, QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 18));
        areaGrad.setColorAt(1.0, QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 0));
        painter.fillPath(fillPath, areaGrad);
    }

    // ── Glow shadow under line ────────────────────────────────────────────────
    {
        QPainterPath shadowPath = linePath;
        QTransform shift;
        shift.translate(0, 3);
        painter.setPen(QPen(glowColor, 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(shadowPath);
    }

    // ── Main line ─────────────────────────────────────────────────────────────
    painter.setPen(QPen(lineColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(linePath);

    // ── Dates at bottom ───────────────────────────────────────────────────────
    if (m_timestamps.size() >= 2 && m_animProgress >= 0.5) {
        painter.setPen(QColor(255, 255, 255, 80));
        painter.setFont(QFont("Segoe UI", 8));

        bool intraday = (m_timestamps.first().date() == m_timestamps.last().date());
        QString tStart = intraday ? m_timestamps.first().toString("hh:mm")
                                  : m_timestamps.first().toString("dd.MM.yyyy");
        QString tEnd   = intraday ? m_timestamps.last().toString("hh:mm")
                                  : m_timestamps.last().toString("dd.MM.yyyy");

        painter.drawText(QRect(marginX, marginY + chartH + 6, 120, 20),
                         Qt::AlignLeft | Qt::AlignTop, tStart);
        painter.drawText(QRect(marginX + chartW - 120, marginY + chartH + 6, 120, 20),
                         Qt::AlignRight | Qt::AlignTop, tEnd);
    }

    // ── Crosshair & Tooltip (only when anim is done) ──────────────────────────
    if (m_animProgress >= 1.0) {
        if (selA != -1 && selB != -1 && selA != selB) {
            // ── Selection HUD ─────────────────────────────────────────────────
            double p1 = m_prices[selA], p2 = m_prices[selB];
            double diffVal = p2 - p1;
            double diffPct = (p1 > 0.0) ? (diffVal / p1 * 100.0) : 0.0;

            QString sign = (diffVal >= 0.0) ? "+" : "";
            QColor hudColor = (diffVal >= 0.0) ? lineColor : QColor(255, 58, 82);

            QString line1 = QString("%1%2 %3   (%4%5%)")
                .arg(sign).arg(QString::number(diffVal, 'f', 2)).arg(cur)
                .arg(sign).arg(QString::number(diffPct, 'f', 2));

            bool sameDay = m_timestamps[selA].date() == m_timestamps[selB].date();
            QString d1 = m_timestamps[selA].toString(sameDay ? "dd.MM.yy hh:mm" : "dd.MM.yy");
            QString d2 = m_timestamps[selB].toString(sameDay ? "hh:mm" : "dd.MM.yy");
            QString line2 = d1 + "  →  " + d2;

            // Draw pill panel at top center
            QFont f1("Segoe UI", 11, QFont::Bold);
            QFont f2("Segoe UI", 8);
            QFontMetrics fm1(f1), fm2(f2);
            int w1 = fm1.horizontalAdvance(line1);
            int w2 = fm2.horizontalAdvance(line2);
            int panelW = qMax(w1, w2) + 32;
            int panelH = 48;
            int panelX = (width() - panelW) / 2;
            int panelY = 4;

            // Panel background
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(22, 22, 28, 220));
            painter.drawRoundedRect(panelX, panelY, panelW, panelH, 8, 8);

            // Colored top border line on panel
            painter.setPen(QPen(hudColor, 2));
            painter.drawLine(panelX + 8, panelY, panelX + panelW - 8, panelY);

            painter.setFont(f1);
            painter.setPen(hudColor);
            painter.drawText(QRect(panelX, panelY + 6, panelW, 24), Qt::AlignCenter, line1);

            painter.setFont(f2);
            painter.setPen(QColor(255, 255, 255, 110));
            painter.drawText(QRect(panelX, panelY + 28, panelW, 16), Qt::AlignCenter, line2);

        } else if (m_hoveredIndex != -1 && m_hoveredIndex < m_prices.size()) {
            // ── Hover Crosshair ───────────────────────────────────────────────
            double hx = indexToX(m_hoveredIndex, m_prices.size());
            double hy = priceToY(m_prices[m_hoveredIndex]);

            // Vertical crosshair line
            painter.setPen(QPen(QColor(255, 255, 255, 35), 1, Qt::SolidLine));
            painter.drawLine(QPointF(hx, marginY), QPointF(hx, marginY + chartH));

            // Horizontal crosshair line
            painter.setPen(QPen(QColor(255, 255, 255, 20), 1, Qt::SolidLine));
            painter.drawLine(QPointF(marginX, hy), QPointF(marginX + chartW, hy));

            // Glow circle
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(lineColor.red(), lineColor.green(), lineColor.blue(), 35));
            painter.drawEllipse(QPointF(hx, hy), 11, 11);

            // Inner circle
            painter.setBrush(lineColor);
            painter.setPen(QPen(QColor(14, 14, 18), 2));
            painter.drawEllipse(QPointF(hx, hy), 5, 5);

            // ── Tooltip panel near cursor ─────────────────────────────────────
            QString dateStr = (m_timestamps[m_hoveredIndex].time() == QTime(0, 0))
                ? m_timestamps[m_hoveredIndex].toString("dd.MM.yyyy")
                : m_timestamps[m_hoveredIndex].toString("dd.MM.yyyy  hh:mm");
            QString priceStr = QString::number(m_prices[m_hoveredIndex], 'f', 2) + " " + cur;

            QFont fPrice("Segoe UI", 12, QFont::Bold);
            QFont fDate("Segoe UI", 8);
            QFontMetrics fmP(fPrice), fmD(fDate);
            int tw = qMax(fmP.horizontalAdvance(priceStr), fmD.horizontalAdvance(dateStr)) + 24;
            int th = 50;

            // Position tooltip: prefer right side, flip left if near right edge
            int tx = hx + 14;
            if (tx + tw > width() - 4) tx = hx - tw - 14;
            int ty = hy - th / 2;
            ty = qBound(marginY, ty, marginY + chartH - th);

            // Tooltip background
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(22, 22, 28, 230));
            painter.drawRoundedRect(tx, ty, tw, th, 8, 8);

            // Colored left accent line
            painter.setBrush(lineColor);
            painter.drawRoundedRect(tx, ty + 6, 3, th - 12, 2, 2);

            // Price text
            painter.setFont(fPrice);
            painter.setPen(lineColor);
            painter.drawText(QRect(tx + 10, ty + 4, tw - 14, 26), Qt::AlignLeft | Qt::AlignVCenter, priceStr);

            // Date text
            painter.setFont(fDate);
            painter.setPen(QColor(255, 255, 255, 100));
            painter.drawText(QRect(tx + 10, ty + 28, tw - 14, 18), Qt::AlignLeft | Qt::AlignVCenter, dateStr);

        } else {
            // ── Idle hint ─────────────────────────────────────────────────────
            painter.setPen(QColor(255, 255, 255, 55));
            painter.setFont(QFont("Segoe UI", 8));
            painter.drawText(QRect(0, 6, width(), 20), Qt::AlignCenter,
                "Najedź, aby zobaczyć cenę  ·  Przeciągnij, aby zmierzyć zmianę");
        }
    }

    // ── Chart border ─────────────────────────────────────────────────────────
    painter.setPen(QPen(QColor(255, 255, 255, 14), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRect(marginX, marginY, chartW, chartH));
}


// ─────────────────────────────────────────────────────────────────────────────
// ChartWindow Implementation
// ─────────────────────────────────────────────────────────────────────────────

ChartWindow::ChartWindow(const QString &displayName, const QString &yahooTicker, bool isNbpGold, QWidget *parent)
    : QDialog(parent), m_displayName(displayName), m_yahooTicker(yahooTicker),
      m_isNbpGold(isNbpGold), m_isConvertedPln(false), m_range("30d"),
      m_networkManager(nullptr), m_titleLabel(nullptr), m_canvas(nullptr) {

    m_networkManager = new QNetworkAccessManager(this);

    setWindowTitle("Wykres – " + m_displayName);
    resize(680, 460);
    setMinimumSize(480, 340);

    setStyleSheet(
        "QDialog {"
        "  background-color: #0e0e12;"
        "  color: #ffffff;"
        "  border-radius: 12px;"
        "}"
    );

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 16, 16, 12);
    mainLayout->setSpacing(10);

    // ── Header ────────────────────────────────────────────────────────────────
    QHBoxLayout *headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(8);

    m_titleLabel = new QLabel(m_displayName, this);
    m_titleLabel->setStyleSheet(
        "font-size: 18px;"
        "font-weight: 700;"
        "color: #FFFFFF;"
        "letter-spacing: 0.3px;"
    );
    headerLayout->addWidget(m_titleLabel);
    headerLayout->addStretch();

    // Range buttons
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(4);

    QButtonGroup *rangeGroup = new QButtonGroup(this);
    rangeGroup->setExclusive(true);

    QStringList rangeVals   = {"24h", "7d", "30d", "3mo", "6mo", "1y", "10y"};
    QStringList rangeLabels = {"24h", "7 dni", "30 dni", "3 mies.", "6 mies.", "1 rok", "10 lat"};

    QString btnStyleBase =
        "QPushButton {"
        "  background-color: rgba(255,255,255,0.05);"
        "  color: rgba(255,255,255,0.55);"
        "  border: 1px solid rgba(255,255,255,0.10);"
        "  border-radius: 7px;"
        "  padding: 5px 12px;"
        "  font-size: 11px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "  background-color: rgba(255,255,255,0.10);"
        "  color: #FFFFFF;"
        "  border-color: rgba(255,255,255,0.20);"
        "}"
        "QPushButton:checked {"
        "  background-color: rgba(0, 230, 118, 0.14);"
        "  color: #00E676;"
        "  border: 1px solid rgba(0, 230, 118, 0.5);"
        "}";

    for (int i = 0; i < rangeVals.size(); ++i) {
        QPushButton *btn = new QPushButton(rangeLabels[i], this);
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(btnStyleBase);
        if (rangeVals[i] == m_range) btn->setChecked(true);

        btnLayout->addWidget(btn);
        rangeGroup->addButton(btn);

        QString rv = rangeVals[i];
        connect(btn, &QPushButton::clicked, this, [this, rv]() {
            m_range = rv;
            fetchData();
        });
    }
    headerLayout->addLayout(btnLayout);
    mainLayout->addLayout(headerLayout);

    // ── Divider ───────────────────────────────────────────────────────────────
    QFrame *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet("background-color: rgba(255,255,255,0.07); max-height: 1px; border: none;");
    mainLayout->addWidget(sep);

    // ── Canvas ────────────────────────────────────────────────────────────────
    m_canvas = new ChartCanvas(this);
    m_canvas->setMinimumHeight(220);
    mainLayout->addWidget(m_canvas, 1);

    // ── Center on screen ─────────────────────────────────────────────────────
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect sg = screen->geometry();
        move(sg.left() + (sg.width() - width()) / 2,
             sg.top()  + (sg.height() - height()) / 2);
    }

    // ── Fade-in animation ─────────────────────────────────────────────────────
    setWindowOpacity(0.0);
    auto *anim = new QPropertyAnimation(this, "windowOpacity", this);
    anim->setDuration(220);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);

    fetchData();
}

ChartWindow::~ChartWindow() {}

void ChartWindow::fetchData() {
    m_canvas->setLoading();

    // Remap PLN crypto pairs to USD for history (Yahoo doesn't have BTC-PLN history)
    if (m_yahooTicker == "BTC-PLN") {
        m_yahooTicker  = "BTC-USD";
        m_isConvertedPln = true;
    } else if (m_yahooTicker == "ETH-PLN") {
        m_yahooTicker  = "ETH-USD";
        m_isConvertedPln = true;
    }

    QString interval = "1d";
    if (m_range == "24h")       interval = "5m";
    else if (m_range == "7d")   interval = "1h";
    else if (m_range == "10y")  interval = "1mo";

    if (m_isNbpGold) {
        if (m_range == "10y") {
            QUrl url("https://query1.finance.yahoo.com/v8/finance/chart/GC=F?interval=1mo&range=10y");
            QNetworkRequest req(url);
            req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
            req.setHeader(QNetworkRequest::UserAgentHeader,
                "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36");
            QNetworkReply *reply = m_networkManager->get(req);
            connect(reply, &QNetworkReply::finished, this, &ChartWindow::onYahooFinished);
        } else {
            int days = 30;
            if (m_range == "24h")       days = 2;
            else if (m_range == "7d")   days = 7;
            else if (m_range == "3mo")  days = 90;
            else if (m_range == "6mo")  days = 180;
            else if (m_range == "1y")   days = 365;

            QUrl url(QString("https://api.nbp.pl/api/cenyzlota/last/%1?format=json").arg(days));
            QNetworkRequest req(url);
            req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
            QNetworkReply *reply = m_networkManager->get(req);
            connect(reply, &QNetworkReply::finished, this, &ChartWindow::onNbpFinished);
        }
    } else {
        QUrl url(QString("https://query1.finance.yahoo.com/v8/finance/chart/%1?interval=%2&range=%3")
                     .arg(m_yahooTicker, interval, m_range));
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
        req.setHeader(QNetworkRequest::UserAgentHeader,
            "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36");
        QNetworkReply *reply = m_networkManager->get(req);
        connect(reply, &QNetworkReply::finished, this, &ChartWindow::onYahooFinished);
    }
}

void ChartWindow::onYahooFinished() {
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        // Fallback for PLN crypto pairs
        if (m_yahooTicker == "BTC-PLN") {
            m_yahooTicker  = "BTC-USD";
            m_displayName  = "BTC/USD (Fallback)";
            if (m_titleLabel) m_titleLabel->setText(m_displayName);
            fetchData(); return;
        } else if (m_yahooTicker == "ETH-PLN") {
            m_yahooTicker  = "ETH-USD";
            m_displayName  = "ETH/USD (Fallback)";
            if (m_titleLabel) m_titleLabel->setText(m_displayName);
            fetchData(); return;
        }
        m_canvas->setError(reply->errorString());
        return;
    }

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) { m_canvas->setError("Błąd parsowania JSON"); return; }

    QJsonObject root  = doc.object();
    QJsonObject chart = root["chart"].toObject();
    QJsonArray  resList = chart["result"].toArray();
    if (resList.isEmpty()) { m_canvas->setError("Brak danych historycznych"); return; }

    QJsonObject result    = resList[0].toObject();
    QJsonObject indicators = result["indicators"].toObject();
    QJsonArray  quoteList  = indicators["quote"].toArray();
    if (quoteList.isEmpty()) { m_canvas->setError("Brak danych notowań"); return; }

    QJsonObject quote       = quoteList[0].toObject();
    QJsonArray  closePrices = quote["close"].toArray();
    QJsonArray  tsJson      = result["timestamp"].toArray();

    QVector<double>    prices;
    QVector<QDateTime> timestamps;
    int sz = qMin(closePrices.size(), tsJson.size());

    bool isGoldFallback = (m_isNbpGold && m_yahooTicker.isEmpty());

    for (int i = 0; i < sz; ++i) {
        if (!closePrices[i].isNull()) {
            double p = closePrices[i].toDouble();
            if (p <= 0.0) continue;
            if (isGoldFallback)       p = (p * 4.02) / 31.1035;
            else if (m_isConvertedPln) p = p * 4.02;
            prices.append(p);
            timestamps.append(QDateTime::fromSecsSinceEpoch(tsJson[i].toVariant().toLongLong()));
        }
    }

    if (prices.isEmpty()) m_canvas->setError("Wszystkie ceny są puste");
    else                  m_canvas->setData(prices, timestamps, m_displayName);
}

void ChartWindow::onNbpFinished() {
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        m_canvas->setError(reply->errorString()); return;
    }

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isArray()) {
        m_canvas->setError("Niepoprawny format NBP"); return;
    }

    QJsonArray arr = doc.array();
    QVector<double>    prices;
    QVector<QDateTime> timestamps;

    for (int i = 0; i < arr.size(); ++i) {
        QJsonObject obj = arr[i].toObject();
        double p = obj["cena"].toDouble();
        QDateTime dt = QDateTime::fromString(obj["data"].toString(), "yyyy-MM-dd");
        if (p > 0.0) {
            prices.append(p);
            timestamps.append(dt);
        }
    }

    if (prices.isEmpty()) m_canvas->setError("Brak notowań złota");
    else                  m_canvas->setData(prices, timestamps, m_displayName);
}
