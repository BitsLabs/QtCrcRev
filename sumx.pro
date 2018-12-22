#-------------------------------------------------
#
# Project created by QtCreator 2016-11-12T14:45:52
#
#-------------------------------------------------
CONFIG += C++11
QT += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets concurrent

TARGET = CRCcalculator
TEMPLATE = app


SOURCES += src/main.cpp\
        src/mainwindow.cpp \
    src/lookuptablewindow.cpp \
    src/crcsolver.cpp \
    src/crcworker.cpp \
    src/crccalculator.cpp \
    src/rcrccalculator.cpp \
    foss/crcany/crc.c \
    foss/crcany/crcdbl.c \
    foss/crcany/crcgen.c \
    foss/crcany/model.c

HEADERS  += src/mainwindow.h \
    src/lookuptablewindow.h \
    src/crcsolver.h \
    src/crcworker.h \
    src/crccalculator.h \
    src/rcrccalculator.h \
    foss/crcany/crc.h \
    foss/crcany/crcdbl.h \
    foss/crcany/model.h \
    src/tooltips.h

FORMS    += src/mainwindow.ui \
    src/lookuptablewindow.ui

DEFINES += BUILD_SUMX

RESOURCES += \
    src/resource.qrc

