#include "OrbitCamera.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

OrbitCamera::OrbitCamera(
    float yawDegrees,
    float pitchDegrees,
    float distance,
    const glm::vec3& target)
    : defaultYaw_(yawDegrees)
    , defaultPitch_(pitchDegrees)
    , defaultDistance_(distance)
    , defaultTarget_(target)
    , yaw_(yawDegrees)
    , pitch_(pitchDegrees)
    , distance_(distance)
    , target_(target)
{
}

void OrbitCamera::orbit(float deltaX, float deltaY)
{
    yaw_ -= deltaX * orbitSensitivity_;
    pitch_ += deltaY * orbitSensitivity_;
    pitch_ = std::clamp(pitch_, -89.0f, 89.0f);
}

void OrbitCamera::pan(float deltaX, float deltaY)
{
    const glm::vec3 forward = glm::normalize(target_ - getPosition());
    const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
    const glm::vec3 up = glm::normalize(glm::cross(right, forward));

    const float scale = distance_ * panSensitivity_;
    target_ -= right * (deltaX * scale);
    target_ += up * (deltaY * scale);
}

void OrbitCamera::zoom(float scrollY)
{
    distance_ *= std::exp(-scrollY * zoomFactor_);
    distance_ = std::clamp(distance_, 1.2f, 25.0f);
}

void OrbitCamera::reset()
{
    yaw_ = defaultYaw_;
    pitch_ = defaultPitch_;
    distance_ = defaultDistance_;
    target_ = defaultTarget_;
}

glm::vec3 OrbitCamera::getPosition() const
{
    const float yawRad = glm::radians(yaw_);
    const float pitchRad = glm::radians(pitch_);

    const float cosPitch = std::cos(pitchRad);
    const glm::vec3 offset(
        distance_ * cosPitch * std::sin(yawRad),
        distance_ * std::sin(pitchRad),
        distance_ * cosPitch * std::cos(yawRad)
    );
    return target_ + offset;
}

glm::mat4 OrbitCamera::getViewMatrix() const
{
    return glm::lookAt(getPosition(), target_, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 OrbitCamera::getProjectionMatrix(float aspectRatio) const
{
    return glm::perspective(glm::radians(fovDegrees_), aspectRatio, nearPlane_, farPlane_);
}
