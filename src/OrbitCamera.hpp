#pragma once

#include <glm/glm.hpp>

class OrbitCamera
{
public:
    OrbitCamera(
        float yawDegrees = 45.0f,
        float pitchDegrees = 25.0f,
        float distance = 4.5f,
        const glm::vec3& target = glm::vec3(0.0f)
    );

    void orbit(float deltaX, float deltaY);
    void pan(float deltaX, float deltaY);
    void zoom(float scrollY);
    void reset();

    glm::vec3 getPosition() const;
    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspectRatio) const;

    const glm::vec3& getTarget() const { return target_; }
    float getDistance() const { return distance_; }

private:
    float defaultYaw_;
    float defaultPitch_;
    float defaultDistance_;
    glm::vec3 defaultTarget_;

    float yaw_;
    float pitch_;
    float distance_;
    glm::vec3 target_;

    float fovDegrees_ = 45.0f;
    float nearPlane_ = 0.05f;
    float farPlane_ = 100.0f;
    float orbitSensitivity_ = 0.25f;
    float panSensitivity_ = 0.0018f;
    float zoomFactor_ = 0.12f;
};
