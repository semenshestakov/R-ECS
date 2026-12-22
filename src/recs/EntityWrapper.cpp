#include "ecs/entities/EntityWrapper.hpp"
#include "ecs/entities/EntitiesManager.hpp"


ecs::EntityWrapper::EntityWrapper(const Entity& entity, EntitiesManager& entitiesManager) :
    m_entity(entity),
    m_managerRef(entitiesManager)
{
}

bool ecs::EntityWrapper::IsAlive() const
{
    return m_managerRef.get().IsAlive(m_entity);
}

void ecs::EntityWrapper::SelfDestroy() const
{
    return m_managerRef.get().Destroy(m_entity);
}

bool ecs::EntityWrapper::HasTagById(const componentId_t tagId) const
{
    return m_managerRef.get().HasTagById(m_entity, tagId);
}

