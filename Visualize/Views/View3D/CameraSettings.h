#pragma once

#include <QObject>

namespace GViS::Visualize::Views::View3D {

class CameraSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(float centerX READ centerX WRITE setCenterX NOTIFY changed)
    Q_PROPERTY(float centerY READ centerY WRITE setCenterY NOTIFY changed)
    Q_PROPERTY(float centerZ READ centerZ WRITE setCenterZ NOTIFY changed)
    Q_PROPERTY(float distance READ distance WRITE setDistance NOTIFY changed)
    Q_PROPERTY(float yaw READ yaw WRITE setYaw NOTIFY changed)
    Q_PROPERTY(float pitch READ pitch WRITE setPitch NOTIFY changed)
    Q_PROPERTY(float roll READ roll WRITE setRoll NOTIFY changed)
    Q_PROPERTY(bool initialized READ initialized WRITE setInitialized NOTIFY changed)

  public:
    static constexpr int formatVersion = 1;

    explicit CameraSettings(QObject* parent = nullptr) : QObject(parent) {}

    float centerX() const { return m_centerX; }
    float centerY() const { return m_centerY; }
    float centerZ() const { return m_centerZ; }
    float distance() const { return m_distance; }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    float roll() const { return m_roll; }
    bool initialized() const { return m_initialized; }

    void setCenterX(float value) { setValue(m_centerX, value); }
    void setCenterY(float value) { setValue(m_centerY, value); }
    void setCenterZ(float value) { setValue(m_centerZ, value); }
    void setDistance(float value) { setValue(m_distance, value); }
    void setYaw(float value) { setValue(m_yaw, value); }
    void setPitch(float value) { setValue(m_pitch, value); }
    void setRoll(float value) { setValue(m_roll, value); }
    void setInitialized(bool value) {
        if (m_initialized == value)
            return;
        m_initialized = value;
        emit changed();
    }

  signals:
    void changed();

  private:
    template <typename T>
    void setValue(T& target, T value) {
        if (qFuzzyCompare(target, value))
            return;
        target = value;
        emit changed();
    }

    float m_centerX = 0.0f;
    float m_centerY = 0.0f;
    float m_centerZ = 0.0f;
    float m_distance = 10.0f;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    float m_roll = 0.0f;
    bool m_initialized = false;
};

} // namespace GViS::Visualize::Views::View3D
