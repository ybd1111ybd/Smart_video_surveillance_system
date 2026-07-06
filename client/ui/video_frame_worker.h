#pragma once

#include <atomic>
#include <string>

#include <QImage>
#include <QObject>

#include "video/rtsp_frame_reader.h"

namespace svss::client {

class VideoFrameWorker : public QObject {
    Q_OBJECT

public:
    explicit VideoFrameWorker(std::string rtsp_url, QObject* parent = nullptr);

public slots:
    void run();
    void stop();

signals:
    void frameReady(const QImage& image);
    void statusChanged(const QString& status);
    void errorOccurred(const QString& error);
    void finished();

private:
    std::string rtsp_url_;
    std::atomic<bool> stop_requested_{false};
};

}  // namespace svss::client
