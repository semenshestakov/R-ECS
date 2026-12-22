#pragma once
#include <cassert>
#include <utility>
#include "../EntityWrapper.hpp"
#include "ecs/components/ComponentRegistrator.hpp"


template<ecs::IsComponent ComponentCls>
ComponentCls& ecs::EntityWrapper::GetComponent()
{
    ComponentCls* componentPtr = TryGetComponent<ComponentCls>();
    assert(componentPtr != nullptr);
    return *componentPtr;
}

template<ecs::IsComponent ComponentCls>
const ComponentCls& ecs::EntityWrapper::GetComponent() const
{
    const ComponentCls* componentPtr = TryGetComponent<ComponentCls>();
    assert(componentPtr != nullptr);
    return *componentPtr;
}

template<ecs::IsComponent ComponentCls>
ComponentCls* ecs::EntityWrapper::TryGetComponent()
{
    return m_managerRef.get().TryGetComponent<ComponentCls>(m_entity);
}

template<ecs::IsComponent ComponentCls>
const ComponentCls* ecs::EntityWrapper::TryGetComponent() const
{
    return std::as_const(m_managerRef.get()).TryGetComponent<ComponentCls>(m_entity);
}

template<ecs::IsTag TagCls>
bool ecs::EntityWrapper::HasTag() const
{
    return HasTagById(ComponentRegistrator::GetComponentId<TagCls>());
}
