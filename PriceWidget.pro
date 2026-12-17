QT       += core gui widgets network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

SOURCES += \
    main.cpp \
    pricewidget.cpp \
    chartwindow.cpp

HEADERS += \
    pricewidget.h \
    chartwindow.h

TARGET = NakladkaFinansowa
TEMPLATE = app
