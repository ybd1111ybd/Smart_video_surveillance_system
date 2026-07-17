#pragma once

#include <atomic>
#include <memory>
#include <string>

#include <QImage>
#include <QObject>

#include "video/video_frame_source.h"

namespace svss::client {

class VideoFrameWorker : public QObject {
    Q_OBJECT

public:
    explicit VideoFrameWorker(std::unique_ptr<VideoFrameSource> source,
                              QObject* parent = nullptr);

public slots:
    void run();
    void stop();

signals:
    void frameReady(const QImage& image, qint64 pts_ms, qint64 sequence);
    void statusChanged(const QString& status);
    void errorOccurred(const QString& error);
    void finished();

private:
    std::unique_ptr<VideoFrameSource> source_;
    std::atomic<bool> stop_requested_{false};
};

}  // namespace svss::client
