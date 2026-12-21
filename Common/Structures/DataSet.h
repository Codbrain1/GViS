#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <qcontainerfwd.h>
#include <qhashfunctions.h>
#include <array>
#include <cstddef>
#include <expected>
#include <utility>
#include <variant>
#include <vector>

namespace GViS::IO {

/*
 * ParticleData - контейнер для данных представленных в виде частиц
 * может хранить как AOS так и SAO данные
 * может хранить 2D и 3D данные
 */
class ParticleData {
  public:
    /**
     *координаты частиц в хранятся в формате xyz,xyz,...
     */
    using Vec3f = std::array<float, 3>;  // 12 byte
    using Vec3d = std::array<double, 3>; // 24 byte
    using Vec2f = std::array<float, 2>;  // 8 byte
    using Vec2d = std::array<double, 2>; // 16 byte

    /*
     * хранит позиции частиц, в для различных сочетаний типов
     */
    using PositionsVariant = std::
        variant<std::vector<Vec2d>, std::vector<Vec2f>, std::vector<Vec3d>, std::vector<Vec3f>>;


    /*
     * хранит именованные поля частиц
     */
    using FieldData = std::variant<std::vector<double>,
                                   std::vector<float>,
                                   std::vector<int>,
                                   std::vector<unsigned int>>;

    /**
     * возвращает массив значений по которым будут раскрашены частицы
     */
    const FieldData* getField(const QString& field) const {
        auto it = m_fields.constFind(field);
        return it == m_fields.cend() ? nullptr : &it.value();
    }

    /*
     * возвращает массив с позициями частиц в виде (x,y,z...)
     */
    const PositionsVariant& getPositions() const {
        return m_positions;
    }

    /*
     * Получаем количество частиц в наборе
     */
    std::size_t particleCount() const {
        return std::visit([](const auto& values) { return values.size(); }, m_positions);
    }

    /*
     * Получаем размерность массива с частицами (поддерживается 2d и 3d)
     */
    std::size_t dimensions() const {
        return std::visit(
            [](const auto& values) { return values.empty() ? std::size_t{0} : values[0].size(); },
            m_positions);
    }

    /*
     * Задаем массив в позициями частиц
     */
    std::expected<void, QString> setPositions(PositionsVariant positions) {
        const std::size_t newParticleCount =
            std::visit([](const auto& values) { return values.size(); }, positions);

        for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it) {
            if (fieldSizeOf(it.value()) != newParticleCount)
                return std::unexpected(
                    QStringLiteral("Field size does not match particle count: ") + it.key());
        }

        m_positions = std::move(positions);
        return {};
    }

    QStringList getFields() const {
        QStringList res = m_fields.keys();
        res.sort();
        return res;
    }

    std::expected<void, QString> addField(const QString& field_name, FieldData field_data) {
        if (field_name.isEmpty())
            return std::unexpected(QStringLiteral("Field name must not be empty"));
        if (m_fields.contains(field_name))
            return std::unexpected(QStringLiteral("Particle field already exists: ") + field_name);
        if (fieldSizeOf(field_data) != particleCount())
            return std::unexpected(QStringLiteral("Field size does not match particle count: ") +
                                   field_name);

        m_fields.insert(field_name, std::move(field_data));
        return {};
    }

    std::expected<void, QString> removeField(const QString& field_name) {
        if (!m_fields.remove(field_name))
            return std::unexpected(QStringLiteral("Particle field does not exist: ") + field_name);

        return {};
    }


  private:
    static std::size_t fieldSizeOf(const FieldData& field) {
        return std::visit([](const auto& values) { return values.size(); }, field);
    }

    PositionsVariant             m_positions;
    QHash<QString, FieldData> m_fields;
};

class DataSet {
  public:
    ParticleData& particleData() {
        return m_particleData;
    }

    const ParticleData& particleData() const {
        return m_particleData;
    }

  private:
    ParticleData m_particleData;
};


} // namespace GViS::IO