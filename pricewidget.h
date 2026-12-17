#ifndef PRICEWIDGET_H
#define PRICEWIDGET_H

#include <QWidget>
#include <QPoint>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QLabel>
#include <QVector>
#include <QMouseEvent>
#include <QMenu>
#include <QFrame>
#include <QCheckBox>

class ClickableLabel : public QLabel {
    Q_OBJECT
public:
    explicit ClickableLabel(const QString &text, QWidget *parent = nullptr) : QLabel(text, parent) {}
signals:
    void clicked();
protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            emit clicked();
        }
    }
};

struct AssetItem {
    QString displayName;
    QString yahooTicker;      // Ticker symbol on Yahoo Finance (empty if NBP Gold)
    bool isNbpGold = false;
    double price = 0.0;
    double changePercent = 0.0;
    QString displayPrice = "---";
    QString displayChange = "---";
    
    // UI Elements for this asset row
    ClickableLabel *nameLabel = nullptr;
    ClickableLabel *priceLabel = nullptr;
    QLabel *changeLabel = nullptr;
};

class PriceWidget : public QWidget {
    Q_OBJECT

public:
    explicit PriceWidget(QWidget *parent = nullptr);
    ~PriceWidget();

protected:
    // Drag and drop movement events
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    
    // Context menu for frameless window
    void contextMenuEvent(QContextMenuEvent *event) override;

    // Keyboard events (e.g. Esc to exit settings)
    void keyPressEvent(QKeyEvent *event) override;

    // Resize events to update overlay geometry
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void refreshData();
    void onYahooFinished(QNetworkReply *reply);
    void onNbpGoldFinished(QNetworkReply *reply);
    void onSettingsClicked();
    void checkForegroundWindow();
    void toggleStayOnTop();

private:
    void initUI();
    void initAssets();
    void updateUI();
    void alignToTopRight();
    void recalculateAssets();
    void updateFontSize(int size);
    void openChartForAsset(int index);
    void updatePinButtonState();

    // Network & timers
    QNetworkAccessManager *m_networkManager;
    QTimer *m_refreshTimer;
    
    // UI elements
    QFrame *m_settingsOverlay;
    class QPushButton *m_settingsBtn;
    class QPushButton *m_pinBtn;
    QLabel *m_timeLabel;
    int m_fontSize;
public:
    enum StayOnTopMode {
        StayOnTop_None = 0,
        StayOnTop_Smart = 1,
        StayOnTop_Always = 2
    };
private:
    StayOnTopMode m_stayOnTopMode;
    
    // Assets list
    QVector<AssetItem> m_assets;

    // Cache for Yahoo quotes: Ticker -> <Price, Change %>
    QMap<QString, QPair<double, double>> m_latestQuotes;

    // Dragging state
    bool m_dragging;
    QPoint m_dragPosition;
};

#endif // PRICEWIDGET_H
