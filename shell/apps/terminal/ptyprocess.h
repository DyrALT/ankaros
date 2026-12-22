#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QSocketNotifier;

// Sözde terminal (pty) üzerinde çalışan kabuk. Kullanıcının kabuğunu giriş kabuğu olarak başlatır,
// çıktısını received ile verir, girdiyi write ile yazar. Kabuk kapanınca finished yayınlanır.
class PtyProcess : public QObject
{
    Q_OBJECT

public:
    explicit PtyProcess(QObject *parent = nullptr);
    ~PtyProcess() override;

    // environment: kabuğa eklenecek ortam değişkenleri, "AD=değer". command verilirse kabuk yerine
    // o komut çalışır (ilki program, kalanı argümanları).
    bool start(int rows, int columns, const QStringList &environment = {},
               const QStringList &command = {});
    void write(const char *data, size_t size);
    void resize(int rows, int columns);
    // Ön plandaki sürecin çalışma klasörü (sekme başlığı için), bilinmiyorsa boş
    QString workingDirectory() const;

signals:
    void received(const QByteArray &data);
    void finished();

private:
    void read();
    void reap();

    int m_fd = -1;
    int m_pid = -1;
    int m_reapAttempts = 0;
    QSocketNotifier *m_notifier = nullptr;
};
