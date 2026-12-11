#include "BoxRenderer.hpp"
#include "Shader.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <vector>

BoxRenderer::BoxRenderer(const glm::vec3& halfExtents)
    : halfExtents_(halfExtents)
{
}

BoxRenderer::~BoxRenderer()
{
    if (boxEbo_ != 0) glDeleteBuffers(1, &boxEbo_);
    if (boxVbo_ != 0) glDeleteBuffers(1, &boxVbo_);
    if (boxVao_ != 0) glDeleteVertexArrays(1, &boxVao_);

    if (gridVbo_ != 0) glDeleteBuffers(1, &gridVbo_);
    if (gridVao_ != 0) glDeleteVertexArrays(1, &gridVao_);
}

void BoxRenderer::init()
{
    setupBoxMesh();
    setupFloorGrid();
}

void BoxRenderer::setupBoxMesh()
{
    const float hx = halfExtents_.x;
    const float hy = halfExtents_.y;
    const float hz = halfExtents_.z;

    const float vertices[] = {
        -hx, -hy, -hz, // 0: back-bottom-left
         hx, -hy, -hz, // 1: back-bottom-right
         hx,  hy, -hz, // 2: back-top-right
        -hx,  hy, -hz, // 3: back-top-left
        -hx, -hy,  hz, // 4: front-bottom-left
         hx, -hy,  hz, // 5: front-bottom-right
         hx,  hy,  hz, // 6: front-top-right
        -hx,  hy,  hz  // 7: front-top-left
    };

    const unsigned int indices[] = {
        // Bottom face edges
        0, 1,  1, 5,  5, 4,  4, 0,
        // Top face edges
        3, 2,  2, 6,  6, 7,  7, 3,
        // Vertical pillar edges
        0, 3,  1, 2,  5, 6,  4, 7
    };

    glGenVertexArrays(1, &boxVao_);
    glGenBuffers(1, &boxVbo_);
    glGenBuffers(1, &boxEbo_);

    glBindVertexArray(boxVao_);

    glBindBuffer(GL_ARRAY_BUFFER, boxVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, boxEbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void BoxRenderer::setupFloorGrid()
{
    const float y = -halfExtents_.y;
    const int halfCells = 8;
    const float step = 0.25f;
    const float extent = halfCells * step;

    std::vector<float> lines;
    lines.reserve(static_cast<size_t>((halfCells * 2 + 1) * 12));

    for (int i = -halfCells; i <= halfCells; ++i)
    {
        const float coord = i * step;
        // Line parallel to Z
        lines.push_back(coord); lines.push_back(y); lines.push_back(-extent);
        lines.push_back(coord); lines.push_back(y); lines.push_back(extent);
        // Line parallel to X
        lines.push_back(-extent); lines.push_back(y); lines.push_back(coord);
        lines.push_back(extent);  lines.push_back(y); lines.push_back(coord);
    }

    gridVertexCount_ = static_cast<GLsizei>(lines.size() / 3);

    glGenVertexArrays(1, &gridVao_);
    glGenBuffers(1, &gridVbo_);

    glBindVertexArray(gridVao_);

    glBindBuffer(GL_ARRAY_BUFFER, gridVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(lines.size() * sizeof(float)),
        lines.data(),
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void BoxRenderer::render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const
{
    shader.use();
    shader.setMat4("uModel", glm::mat4(1.0f));
    shader.setMat4("uView", view);
    shader.setMat4("uProjection", projection);

    // Draw subtle floor grid
    shader.setVec4("uColor", glm::vec4(0.35f, 0.42f, 0.52f, 0.35f));
    glLineWidth(1.0f);
    glBindVertexArray(gridVao_);
    glDrawArrays(GL_LINES, 0, gridVertexCount_);

    // Draw container box edges
    shader.setVec4("uColor", glm::vec4(0.85f, 0.92f, 1.00f, 1.00f));
    glLineWidth(2.0f);
    glBindVertexArray(boxVao_);
    glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, nullptr);

    glBindVertexArray(0);
}
