#ifndef CHARTWINDOW_H
#define CHARTWINDOW_H

#include <QDialog>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVector>
#include <QDateTime>
#include <QLabel>
#include <QWidget>
#include <QTimer>

class ChartCanvas : public QWidget {
    Q_OBJECT
public:
    explicit ChartCanvas(QWidget *parent = nullptr);

    void setData(const QVector<double> &prices, const QVector<QDateTime> &timestamps, const QString &displayName);
    void setLoading();
    void setError(const QString &errorStr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private slots:
    void tickAnimation();

private:
    int getIndexFromMouseX(int mouseX);

    QVector<double> m_prices;
    QVector<QDateTime> m_timestamps;
    QString m_displayName;

    bool m_loading;
    bool m_error;
    QString m_errorString;

    int m_hoveredIndex;
    bool m_isSelecting;
    int m_selectStartIndex;
    int m_selectEndIndex;

    // Animation
    QTimer *m_animTimer;
    double m_animProgress; // 0.0 -> 1.0
};

class ChartWindow : public QDialog {
    Q_OBJECT

public:
    ChartWindow(const QString &displayName, const QString &yahooTicker, bool isNbpGold, QWidget *parent = nullptr);
    ~ChartWindow();

private slots:
    void onYahooFinished();
    void onNbpFinished();

private:
    void fetchData();

    QString m_displayName;
    QString m_yahooTicker;
    bool m_isNbpGold;
    bool m_isConvertedPln;
    QString m_range; // "24h", "7d", "30d", "1y", "10y"

    QNetworkAccessManager *m_networkManager;
    QLabel *m_titleLabel;
    ChartCanvas *m_canvas;
};

#endif // CHARTWINDOW_H
