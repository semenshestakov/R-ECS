#include <gtest/gtest.h>
#include "ecs/entities/EntitiesManager.hpp"

#include <set>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ComponentsClass.hpp"
#include "ecs/entities/PrefabEntity.hpp"


using namespace ecs;

class EntitiesManagerTest : public ::testing::Test
{
protected:
    EntitiesManager manager;

    static PrefabEntity Create2DPrefab(float x = 1.f, float y = 2.f)
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(x, y);
        return prefab;
    }

    static PrefabEntity Create3DPrefab()
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position3d>();
        return prefab;
    }

    static PrefabEntity CreateMixedPrefab()
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(10.f, 20.f);
        prefab.AddComponent<Position3d>();
        return prefab;
    }

    static PrefabEntity CreateTestIdPrefab()
    {
        PrefabEntity prefab;
        prefab.AddComponent<TestId>();
        return prefab;
    }
};


TEST_F(EntitiesManagerTest, CreateEntity_FromPrefab)
{
    auto prefab = Create2DPrefab(5.f, 6.f);

    const EntityWrapper entity = manager.Create(prefab);

    EXPECT_TRUE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 1);
}


TEST_F(EntitiesManagerTest, GetComponent_ReturnsCorrectDataUseManger)
{
    auto prefab = Create2DPrefab(3.f, 4.f);
    const auto entity = manager.Create(prefab);

    const auto& pos = manager.GetComponent<Position2d>(entity.getEntity());

    EXPECT_FLOAT_EQ(pos.x, 3.f);
    EXPECT_FLOAT_EQ(pos.y, 4.f);
}


TEST_F(EntitiesManagerTest, GetComponent_ReturnsCorrectDataEntityWrapper)
{
    auto prefab = Create2DPrefab(3.f, 4.f);
    const auto entity = manager.Create(prefab);

    const auto& pos = entity.GetComponent<Position2d>();
    EXPECT_FLOAT_EQ(pos.x, 3.f);
    EXPECT_FLOAT_EQ(pos.y, 4.f);
}


TEST_F(EntitiesManagerTest, TryGetComponent_ReturnsNullIfNotExists)
{
    auto prefab = Create2DPrefab();
    auto entity = manager.Create(prefab);

    auto* pos3d = entity.TryGetComponent<Position3d>();

    EXPECT_EQ(pos3d, nullptr);
}


TEST_F(EntitiesManagerTest, MultipleComponents_WorkCorrectly)
{
    auto prefab = CreateMixedPrefab();
    auto entity = manager.Create(prefab);

    const auto& pos2d = entity.GetComponent<Position2d>();
    const auto& pos3d = entity.GetComponent<Position3d>();

    EXPECT_FLOAT_EQ(pos2d.x, 10.f);
    EXPECT_FLOAT_EQ(pos2d.y, 20.f);

    EXPECT_FLOAT_EQ(pos3d.x, 1.f);
    EXPECT_FLOAT_EQ(pos3d.y, 2.f);
    EXPECT_FLOAT_EQ(pos3d.z, 3.f);
}


TEST_F(EntitiesManagerTest, DestroyEntity_RemovesEntity)
{
    auto prefab = Create2DPrefab();
    const auto entity = manager.Create(prefab);

    manager.Destroy(entity);

    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, DestroyAndCreate_ReusesEntity)
{
    auto prefab1 = Create2DPrefab();
    const auto e1 = manager.Create(prefab1);
    manager.Destroy(e1);

    auto prefab2 = Create2DPrefab();
    const auto e2 = manager.Create(prefab2);

    EXPECT_TRUE(manager.IsAlive(e2));
    EXPECT_EQ(manager.size(), 1);
}


TEST_F(EntitiesManagerTest, Destroy_SwapRemovePreservesRecycledEntityVersion)
{
    const auto first = manager.Create<Entity>(Create2DPrefab(1.f));
    const auto stale = manager.Create<Entity>(Create2DPrefab(2.f));
    manager.Destroy(stale);
    const auto current = manager.Create<Entity>(Create2DPrefab(3.f));
    ASSERT_EQ(current.id, stale.id);
    ASSERT_NE(current.version, first.version);

    manager.Destroy(first);

    EXPECT_FALSE(manager.IsAlive(first));
    EXPECT_FALSE(manager.IsAlive(stale));
    ASSERT_TRUE(manager.IsAlive(current));
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(current).x, 3.f);
}


TEST_F(EntitiesManagerTest, Destructor_IsCalled)
{
    DestructorTest::testValue = false;

    PrefabEntity prefab;
    prefab.AddComponent<DestructorTest>();

    const auto entity = manager.Create(prefab);

    manager.Destroy(entity);

    EXPECT_TRUE(DestructorTest::testValue);
}


TEST_F(EntitiesManagerTest, View_SingleComponent)
{
    manager.Create(Create2DPrefab());
    manager.Create(Create2DPrefab());

    size_t count = 0;

    for (auto [pos] : manager.view<Position2d>())
    {
        EXPECT_FLOAT_EQ(pos.x, 1.f);
        count++;
    }

    EXPECT_EQ(count, 2);
}


TEST_F(EntitiesManagerTest, View_MultipleComponents)
{
    manager.Create(CreateMixedPrefab());
    manager.Create(CreateMixedPrefab());

    size_t count = 0;

    for (auto [pos2d, pos3d] : manager.view<Position2d, Position3d>())
    {
        EXPECT_FLOAT_EQ(pos2d.x, 10.f);
        EXPECT_FLOAT_EQ(pos3d.z, 3.f);
        count++;
    }

    EXPECT_EQ(count, 2);
}

TEST_F(EntitiesManagerTest, View_FiltersEntities)
{
    manager.Create(Create2DPrefab());
    manager.Create(Create3DPrefab());

    size_t count = 0;

    for (auto [pos2d] : manager.view<Position2d>())
    {
        count++;
    }

    EXPECT_EQ(count, 1);
}


TEST_F(EntitiesManagerTest, View_Entity_YieldsAliveHandlesWithComponents)
{
    std::set<Entity> created;
    created.insert(manager.Create<Entity>(Create2DPrefab(1.f, 2.f)));
    created.insert(manager.Create<Entity>(Create2DPrefab(3.f, 4.f)));
    created.insert(manager.Create<Entity>(Create2DPrefab(5.f, 6.f)));

    std::set<Entity> seen;

    for (auto [entity, pos] : manager.view<Entity, Position2d>())
    {
        EXPECT_TRUE(manager.IsAlive(entity));
        // The handle yielded next to the components resolves to the very same slot.
        EXPECT_EQ(&pos, &manager.GetComponent<Position2d>(entity));
        seen.insert(entity);
    }

    EXPECT_EQ(seen, created);
}


TEST_F(EntitiesManagerTest, View_Entity_MultipleComponents)
{
    const auto a = manager.Create<Entity>(CreateMixedPrefab());
    const auto b = manager.Create<Entity>(CreateMixedPrefab());
    const std::set<Entity> created {a, b};

    std::set<Entity> seen;
    size_t count = 0;

    for (auto [entity, pos2d, pos3d] : manager.view<Entity, Position2d, Position3d>())
    {
        EXPECT_FLOAT_EQ(pos2d.x, 10.f);
        EXPECT_FLOAT_EQ(pos3d.z, 3.f);
        EXPECT_EQ(&pos2d, &manager.GetComponent<Position2d>(entity));
        EXPECT_EQ(&pos3d, &manager.GetComponent<Position3d>(entity));
        seen.insert(entity);
        count++;
    }

    EXPECT_EQ(count, 2u);
    EXPECT_EQ(seen, created);
}


TEST_F(EntitiesManagerTest, View_Entity_DoesNotAffectArchetypeFilter)
{
    const Entity twoD = manager.Create<Entity>(Create2DPrefab());
    manager.Create<Entity>(Create3DPrefab());   // lacks Position2d — must be skipped

    std::set<Entity> seen;

    for (auto [entity, pos2d] : manager.view<Entity, Position2d>())
    {
        (void)pos2d;
        seen.insert(entity);
    }

    ASSERT_EQ(seen.size(), 1u);
    EXPECT_EQ(*seen.begin(), twoD);
}


TEST_F(EntitiesManagerTest, View_Entity_ReferencesAreWritable)
{
    const Entity e = manager.Create<Entity>(Create2DPrefab(1.f, 1.f));

    for (auto [entity, pos] : manager.view<Entity, Position2d>())
    {
        EXPECT_EQ(entity, e);
        pos.x = 42.f;   // write through the reference yielded beside the handle
    }

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(e).x, 42.f);
}


TEST_F(EntitiesManagerTest, View_Entity_HandleUsableWithManagerApi)
{
    manager.Create<Entity>(Create2DPrefab());
    manager.Create<Entity>(Create2DPrefab());
    manager.Create<Entity>(Create2DPrefab());

    std::vector<Entity> harvested;
    for (auto [entity, pos] : manager.view<Entity, Position2d>())
    {
        (void)pos;
        harvested.push_back(entity);
    }

    ASSERT_EQ(harvested.size(), 3u);
    for (const Entity e : harvested)
    {
        EXPECT_TRUE(manager.IsAlive(e));
        manager.Destroy(e);
    }

    EXPECT_EQ(manager.size(), 0u);

    size_t remaining = 0;
    for (auto [entity, pos] : manager.view<Entity, Position2d>()) { (void)entity; (void)pos; ++remaining; }
    EXPECT_EQ(remaining, 0u);
}


TEST_F(EntitiesManagerTest, View_EntityOnly_YieldsEveryAliveEntity)
{
    std::set<Entity> created;
    created.insert(manager.Create<Entity>(Create2DPrefab()));
    created.insert(manager.Create<Entity>(Create3DPrefab()));
    created.insert(manager.Create<Entity>(CreateMixedPrefab()));

    std::set<Entity> seen;
    for (auto [entity] : manager.view<Entity>())
        seen.insert(entity);

    EXPECT_EQ(seen, created);
}


TEST_F(EntitiesManagerTest, View_Entity_SpansMultipleChunks)
{
    constexpr size_t total = MAX_ENTITIES_IN_CHUNK + 16;

    std::set<Entity> created;
    for (size_t i = 0; i < total; ++i)
        created.insert(manager.Create<Entity>(Create2DPrefab(static_cast<float>(i), 0.f)));
    ASSERT_EQ(created.size(), total);

    std::set<Entity> seen;
    for (auto [entity, pos] : manager.view<Entity, Position2d>())
    {
        // Correct handle even after crossing chunk boundaries.
        EXPECT_EQ(&pos, &manager.GetComponent<Position2d>(entity));
        seen.insert(entity);
    }

    EXPECT_EQ(seen.size(), total);
    EXPECT_EQ(seen, created);
}


TEST_F(EntitiesManagerTest, View_Optional_PresentAndAbsent)
{
    manager.Create(Create2DPrefab(1.f, 2.f));    // Position2d only -> optional absent
    manager.Create(CreateMixedPrefab());         // Position2d + Position3d -> optional present

    size_t with2dOnly = 0;
    size_t withBoth = 0;

    for (auto [pos2d, pos3d] : manager.view<Position2d, Position3d*>())
    {
        static_assert(std::is_pointer_v<decltype(pos3d)>);

        if (pos2d.x == 1.f)
        {
            EXPECT_EQ(pos3d, nullptr);
            ++with2dOnly;
        }
        else
        {
            EXPECT_FLOAT_EQ(pos2d.x, 10.f);
            ASSERT_NE(pos3d, nullptr);
            EXPECT_FLOAT_EQ(pos3d->z, 3.f);
            ++withBoth;
        }
    }

    EXPECT_EQ(with2dOnly, 1u);
    EXPECT_EQ(withBoth, 1u);
}


TEST_F(EntitiesManagerTest, View_Optional_DoesNotAffectArchetypeFilter)
{
    manager.Create(Create2DPrefab());      // matches (has Position2d)
    manager.Create(CreateMixedPrefab());   // matches (has Position2d)
    manager.Create(Create3DPrefab());      // excluded (no Position2d)

    size_t count = 0;
    for (auto [pos2d, pos3d] : manager.view<Position2d, Position3d*>())
    {
        (void)pos2d; (void)pos3d;
        ++count;
    }

    EXPECT_EQ(count, 2u);
}


TEST_F(EntitiesManagerTest, View_Optional_PointerIsWritable)
{
    const Entity e = manager.Create<Entity>(CreateMixedPrefab());

    for (auto [pos2d, pos3d] : manager.view<Position2d, Position3d*>())
    {
        (void)pos2d;
        ASSERT_NE(pos3d, nullptr);
        pos3d->z = 42.f;   // write through the optional pointer
    }

    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(e).z, 42.f);
}


TEST_F(EntitiesManagerTest, View_Optional_WithEntity_MatchesTryGetComponent)
{
    manager.Create(Create2DPrefab());
    manager.Create(CreateMixedPrefab());

    size_t count = 0;
    for (auto [entity, pos2d, pos3d] : manager.view<Entity, Position2d, Position3d*>())
    {
        (void)pos2d;
        // The optional pointer is exactly what TryGetComponent would return for this entity.
        EXPECT_EQ(pos3d, manager.TryGetComponent<Position3d>(entity));
        ++count;
    }

    EXPECT_EQ(count, 2u);
}


TEST_F(EntitiesManagerTest, View_Optional_OnlyOptional_VisitsEveryEntity)
{
    manager.Create(Create2DPrefab());      // no Position3d -> nullptr
    manager.Create(CreateMixedPrefab());   // has Position3d
    manager.Create(Create3DPrefab());      // has Position3d

    size_t total = 0;
    size_t present = 0;

    for (auto [pos3d] : manager.view<Position3d*>())
    {
        ++total;
        if (pos3d != nullptr)
            ++present;
    }

    EXPECT_EQ(total, 3u);     // empty required filter -> every alive entity
    EXPECT_EQ(present, 2u);
}


TEST_F(EntitiesManagerTest, View_Optional_RequiredStillFilters)
{
    manager.Create(CreateMixedPrefab());   // has both
    manager.Create(Create3DPrefab());      // has Position3d but NOT Position2d

    // Position3d required, Position2d optional: only entities owning Position3d match.
    size_t count = 0;
    size_t with2d = 0;
    for (auto [pos3d, pos2d] : manager.view<Position3d, Position2d*>())
    {
        (void)pos3d;
        ++count;
        if (pos2d != nullptr)
            ++with2d;
    }

    EXPECT_EQ(count, 2u);
    EXPECT_EQ(with2d, 1u);
}


TEST_F(EntitiesManagerTest, GetComponents_RequiredAndOptional_Present)
{
    const Entity e = manager.Create<Entity>(CreateMixedPrefab());

    auto [pos2d, pos3d] = manager.GetComponents<Position2d, Position3d*>(e);

    static_assert(std::is_pointer_v<decltype(pos3d)>);

    EXPECT_EQ(&pos2d, &manager.GetComponent<Position2d>(e));
    ASSERT_NE(pos3d, nullptr);
    EXPECT_EQ(pos3d, manager.TryGetComponent<Position3d>(e));
    EXPECT_FLOAT_EQ(pos2d.x, 10.f);
    EXPECT_FLOAT_EQ(pos3d->z, 3.f);
}


TEST_F(EntitiesManagerTest, GetComponents_OptionalAbsent_IsNull)
{
    const Entity e = manager.Create<Entity>(Create2DPrefab(1.f, 2.f));

    auto [pos2d, pos3d] = manager.GetComponents<Position2d, Position3d*>(e);

    EXPECT_FLOAT_EQ(pos2d.x, 1.f);
    EXPECT_EQ(pos3d, nullptr);
}


TEST_F(EntitiesManagerTest, GetComponents_ReferencesAreWritable)
{
    const Entity e = manager.Create<Entity>(CreateMixedPrefab());

    auto [pos2d, pos3d] = manager.GetComponents<Position2d, Position3d*>(e);
    ASSERT_NE(pos3d, nullptr);

    pos2d.x = 7.f;     // required reference
    pos3d->z = 9.f;    // optional pointer

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(e).x, 7.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(e).z, 9.f);
}


TEST_F(EntitiesManagerTest, GetComponents_AllRequired)
{
    const Entity e = manager.Create<Entity>(CreateMixedPrefab());

    auto [pos2d, pos3d] = manager.GetComponents<Position2d, Position3d>(e);

    EXPECT_EQ(&pos2d, &manager.GetComponent<Position2d>(e));
    EXPECT_EQ(&pos3d, &manager.GetComponent<Position3d>(e));
}


TEST_F(EntitiesManagerTest, GetComponents_ConstOverload)
{
    const Entity e = manager.Create<Entity>(CreateMixedPrefab());

    const EntitiesManager& constManager = manager;
    std::tuple<const Position2d&, const Position3d*> components =
        constManager.GetComponents<Position2d, Position3d*>(e);

    EXPECT_FLOAT_EQ(std::get<0>(components).x, 10.f);
    ASSERT_NE(std::get<1>(components), nullptr);
    EXPECT_FLOAT_EQ(std::get<1>(components)->z, 3.f);
}


TEST_F(EntitiesManagerTest, ReuseEntityIds)
{
    const auto entity1 = manager.Create(Create2DPrefab());
    manager.Destroy(entity1);

    const auto entity2 = manager.Create(Create2DPrefab());
    manager.Create(Create2DPrefab());
    manager.Destroy(entity2);

    EXPECT_EQ(entity1.getEntity().id, entity2.getEntity().id);
    EXPECT_NE(entity1.getEntity().version, entity2.getEntity().version);
    EXPECT_EQ(entity1.getEntity().version + 1, entity2.getEntity().version);

    const auto entity3 = manager.Create(Create2DPrefab());
    manager.Destroy(entity3);

    EXPECT_EQ(entity1.getEntity().id, entity3.getEntity().id);
    EXPECT_NE(entity2.getEntity().version, entity3.getEntity().version);
    EXPECT_EQ(entity2.getEntity().version + 1, entity3.getEntity().version);
}


TEST_F(EntitiesManagerTest, UniqueTestId)
{
    constexpr size_t N = 10'000;
    PrefabEntity prefab = CreateTestIdPrefab();
    std::unordered_set<unsigned int> ids;
    std::vector<Entity> entities;

    for (size_t i = INVALID_ENTITY_ID + 1; i < N; ++i)
    {
        EntityWrapper entity = manager.Create(prefab);
        EXPECT_EQ(entity.getEntity().id, i);
        entities.push_back(entity.getEntity());

        entity.GetComponent<TestId>().id = i;
        ids.emplace(i);
    }
    EXPECT_EQ(ids.size(), manager.size());

    for (const Entity& entity : entities)
    {
        EXPECT_EQ(manager.GetComponent<TestId>(entity).id, entity.id);
        ids.erase(manager.GetComponent<TestId>(entity).id);
    }

    EXPECT_TRUE(ids.empty());
}


TEST_F(EntitiesManagerTest, DestroyEntityInMiddle_ComponentsRemainValid)
{
    std::vector<EntityWrapper> entities;

    for (int i = 0; i < 100; ++i)
    {
        auto prefab = Create2DPrefab(static_cast<float>(i), static_cast<float>(i));
        entities.emplace_back(manager.Create(prefab));
    }

    manager.Destroy(entities[50]);

    EXPECT_EQ(manager.size(), 99);

    for (int i = 0; i < 100; ++i)
    {
        if (i == 50)
            continue;

        EXPECT_TRUE(manager.IsAlive(entities[i]));

        const auto& pos = entities[i].GetComponent<Position2d>();
        EXPECT_FLOAT_EQ(pos.x, static_cast<float>(i));
        EXPECT_FLOAT_EQ(pos.y, static_cast<float>(i));
    }
}


TEST_F(EntitiesManagerTest, MassiveMiddleDeletion)
{
    std::vector<EntityWrapper> entities;

    for (int i = 0; i < 1000; ++i)
    {
        auto prefab = Create2DPrefab(static_cast<float>(i), 0.f);
        entities.emplace_back(manager.Create(prefab));
    }

    for (int i = 300; i < 700; ++i)
    {
        manager.Destroy(entities[i]);
    }

    EXPECT_EQ(manager.size(), 600);

    for (int i = 0; i < 1000; ++i)
    {
        if (i >= 300 && i < 700)
        {
            EXPECT_FALSE(manager.IsAlive(entities[i]));
        }
        else
        {
            EXPECT_TRUE(manager.IsAlive(entities[i]));

            const auto& pos = entities[i].GetComponent<Position2d>();
            EXPECT_FLOAT_EQ(pos.x, static_cast<float>(i));
        }
    }
}


TEST_F(EntitiesManagerTest, RemoveEverySecondEntity)
{
    std::vector<EntityWrapper> entities;

    for (int i = 0; i < 500; ++i)
    {
        entities.emplace_back(manager.Create(Create2DPrefab(static_cast<float>(i), 0.f)));
    }

    for (size_t i = 0; i < entities.size(); i += 2)
    {
        manager.Destroy(entities[i]);
    }

    EXPECT_EQ(manager.size(), 250);

    for (size_t i = 1; i < entities.size(); i += 2)
    {
        EXPECT_TRUE(manager.IsAlive(entities[i]));

        const auto& pos = entities[i].GetComponent<Position2d>();
        EXPECT_FLOAT_EQ(pos.x, static_cast<float>(i));
    }
}


TEST_F(EntitiesManagerTest, RemoveMiddleThenInsertAgain)
{
    std::vector<EntityWrapper> entities;

    for (int i = 0; i < 100; ++i)
    {
        entities.emplace_back(manager.Create(Create2DPrefab()));
    }

    Entity removed = entities[50].getEntity();

    manager.Destroy(entities[50]);

    auto newEntity = manager.Create(Create2DPrefab(999.f, 999.f));

    EXPECT_EQ(newEntity.getEntity().id, removed.id);
    EXPECT_EQ(newEntity.getEntity().version,
              removed.version + 1);

    const auto& pos = newEntity.GetComponent<Position2d>();

    EXPECT_FLOAT_EQ(pos.x, 999.f);
    EXPECT_FLOAT_EQ(pos.y, 999.f);
}


TEST_F(EntitiesManagerTest, IsAlive_DefaultConstructedEntity_ReturnsFalse)
{
    Entity invalid{};
    EXPECT_FALSE(manager.IsAlive(invalid));
}


TEST_F(EntitiesManagerTest, TryGetComponent_ExistingComponent_ReturnsNonNull)
{
    auto entity = manager.Create(Create2DPrefab(3.f, 4.f));
    auto* pos = entity.TryGetComponent<Position2d>();

    ASSERT_NE(pos, nullptr);
    EXPECT_FLOAT_EQ(pos->x, 3.f);
    EXPECT_FLOAT_EQ(pos->y, 4.f);
}


TEST_F(EntitiesManagerTest, MutateComponent_ChangesPersist)
{
    auto entity = manager.Create(Create2DPrefab(1.f, 2.f));
    entity.GetComponent<Position2d>().x = 99.f;

    EXPECT_FLOAT_EQ(entity.GetComponent<Position2d>().x, 99.f);
    EXPECT_FLOAT_EQ(entity.GetComponent<Position2d>().y, 2.f);
}


TEST_F(EntitiesManagerTest, View_EmptyManager_NoIterations)
{
    size_t count = 0;
    for (auto [pos] : manager.view<Position2d>())
        ++count;

    EXPECT_EQ(count, 0);
}


TEST_F(EntitiesManagerTest, View_NoMatchingEntities_NoIterations)
{
    manager.Create(Create3DPrefab());

    size_t count = 0;
    for (auto [pos] : manager.view<Position2d>())
        ++count;

    EXPECT_EQ(count, 0);
}


TEST_F(EntitiesManagerTest, MutateComponent_ViaView_ChangesPersist)
{
    manager.Create(Create2DPrefab(1.f, 1.f));
    manager.Create(Create2DPrefab(2.f, 2.f));

    for (auto [pos] : manager.view<Position2d>())
        pos.x = 77.f;

    for (auto [pos] : manager.view<Position2d>())
        EXPECT_FLOAT_EQ(pos.x, 77.f);
}


TEST_F(EntitiesManagerTest, ViewAfterManyRemovalsAndInsertions)
{
    std::vector<Entity> entities;

    entities.reserve(200);
    for (int i = 0; i < 200; ++i)
    {
        entities.emplace_back(manager.Create<Entity>(Create2DPrefab(static_cast<float>(i), 0.f)));
    }

    for (int i = 50; i < 150; ++i)
    {
        manager.Destroy(entities[i]);
    }

    for (int i = 0; i < 100; ++i)
    {
        manager.Create(Create2DPrefab(1000.f + i, 0.f));
    }

    size_t count = 0;

    for (auto [pos] : manager.view<Position2d>())
    {
        (void)pos;
        ++count;
    }

    EXPECT_EQ(count, manager.size());
}


TEST_F(EntitiesManagerTest, Create_Rvalue_InvokesMoveConstructor)
{
    MoveTracker::reset();

    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(42);

    manager.Create(std::move(prefab));

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
}


TEST_F(EntitiesManagerTest, Create_Lvalue_InvokesCopyConstructor)
{
    MoveTracker::reset();

    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(42);

    manager.Create(prefab);

    EXPECT_EQ(MoveTracker::copyCount, 1);
    EXPECT_EQ(MoveTracker::moveCount, 0);
}


TEST_F(EntitiesManagerTest, Create_Rvalue_ComponentDataCorrect)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(42);

    const auto entity = manager.Create(std::move(prefab));

    EXPECT_EQ(entity.GetComponent<MoveTracker>().value, 42);
}


TEST_F(EntitiesManagerTest, Create_Lvalue_ComponentDataCorrect)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(42);

    const auto entity = manager.Create(prefab);

    EXPECT_EQ(entity.GetComponent<MoveTracker>().value, 42);
    const auto entity2 = manager.Create(prefab);
    EXPECT_EQ(entity2.GetComponent<MoveTracker>().value, 42);
}


TEST_F(EntitiesManagerTest, Create_Rvalue_SourceIsMovedFrom)
{
    MoveTracker::reset();

    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(99);

    manager.Create(std::move(prefab));

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
}


TEST_F(EntitiesManagerTest, Create_Rvalue_Position3d_NoExtraAllocation)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position3d>(5.f, 6.f, 7.f);

    const auto entity = manager.Create(std::move(prefab));

    const auto& pos = entity.GetComponent<Position3d>();
    EXPECT_NE(pos.testLeaks, nullptr);
    EXPECT_FLOAT_EQ(pos.x, 5.f);
    EXPECT_FLOAT_EQ(pos.y, 6.f);
    EXPECT_FLOAT_EQ(pos.z, 7.f);
}


TEST_F(EntitiesManagerTest, Create_Lvalue_Position3d_CopyLeavesTestLeaksNull)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position3d>(1.f, 2.f, 3.f);

    const auto entity = manager.Create(prefab);

    const auto& pos = entity.GetComponent<Position3d>();
    EXPECT_EQ(pos.testLeaks, nullptr);
    EXPECT_FLOAT_EQ(pos.x, 1.f);
    EXPECT_FLOAT_EQ(pos.y, 2.f);
    EXPECT_FLOAT_EQ(pos.z, 3.f);
}


TEST_F(EntitiesManagerTest, Create_Rvalue_TemporaryPrefab)
{
    MoveTracker::reset();

    auto makePrefab = [](int v)
    {
        PrefabEntity p;
        p.AddComponent<MoveTracker>(v);
        return p;
    };

    const auto entity = manager.Create(makePrefab(7));

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(entity.GetComponent<MoveTracker>().value, 7);
}


TEST_F(EntitiesManagerTest, Create_Rvalue_MultipleComponents_AllMoved)
{
    MoveTracker::reset();

    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(10);
    prefab.AddComponent<Position2d>(3.f, 4.f);

    const auto entity = manager.Create(std::move(prefab));

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(entity.GetComponent<MoveTracker>().value, 10);
    EXPECT_FLOAT_EQ(entity.GetComponent<Position2d>().x, 3.f);
}


TEST_F(EntitiesManagerTest, Destroy_InvalidEntity_NoOp)
{
    const Entity invalid{};
    manager.Destroy(invalid);
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, Destroy_AlreadyDestroyed_NoDoubleFree)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    manager.Destroy(entity);
    manager.Destroy(entity);

    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, Destroy_LastEntity_NoRelocation)
{
    const auto a = manager.Create<Entity>(Create2DPrefab(1.f, 1.f));
    const auto b = manager.Create<Entity>(Create2DPrefab(2.f, 2.f));

    manager.Destroy(b);

    EXPECT_TRUE(manager.IsAlive(a));
    EXPECT_FALSE(manager.IsAlive(b));
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(a).x, 1.f);
}


TEST_F(EntitiesManagerTest, TypedAccess_ManagerAndWrapperShareSecondChunkData)
{
    auto prefab = Create2DPrefab();
    prefab.AddComponent<Health>();
    prefab.AddTag<Frozen>();
    for (chunkEntityIndex_t i = 0; i < MAX_ENTITIES_IN_CHUNK; ++i)
        manager.Create<Entity>(prefab);

    const auto previous = manager.Create<Entity>(prefab);
    auto wrapper = manager.Create(prefab);
    const auto& readOnly = manager;
    const auto& constWrapper = wrapper;
    const Entity entity = wrapper.getEntity();

    wrapper.GetComponent<Position2d>().x = 42.f;
    manager.GetComponent<Health>(entity).value = 17.f;
    EXPECT_FLOAT_EQ(readOnly.GetComponent<Position2d>(entity).x, 42.f);
    EXPECT_FLOAT_EQ(constWrapper.GetComponent<Health>().value, 17.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(previous).x, 1.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Health>(previous).value, 100.f);
    EXPECT_EQ(readOnly.TryGetComponent<Position2d>(entity), wrapper.TryGetComponent<Position2d>());
    EXPECT_EQ(manager.TryGetComponent<Health>(entity), constWrapper.TryGetComponent<Health>());
    EXPECT_EQ(wrapper.TryGetComponent<Frozen>(), nullptr);
    EXPECT_EQ(readOnly.TryGetComponent<Position3d>(entity), nullptr);

    manager.Destroy(entity);
    EXPECT_EQ(constWrapper.TryGetComponent<Health>(), nullptr);
    EXPECT_EQ(manager.TryGetComponent<Position2d>(entity), nullptr);
}


TEST_F(EntitiesManagerTest, AddComponents_NewComponent_MigratesArchetype)
{
    auto prefab = Create2DPrefab(5.f, 6.f);
    const auto entity = manager.Create<Entity>(prefab);

    manager.AddComponents(entity, Position3d{7.f, 8.f, 9.f});

    EXPECT_TRUE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 1);

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 5.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).y, 6.f);

    const auto& pos3d = manager.GetComponent<Position3d>(entity);
    EXPECT_FLOAT_EQ(pos3d.x, 7.f);
    EXPECT_FLOAT_EQ(pos3d.y, 8.f);
    EXPECT_FLOAT_EQ(pos3d.z, 9.f);
}


TEST_F(EntitiesManagerTest, AddComponents_NewComponent_Rvalue_MoveConstructs)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    LifeStats::reset();
    manager.AddComponents(entity, LifeTracker{42});

    EXPECT_EQ(LifeStats::moveCtor, 1);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(LifeStats::moveAssign, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 42);
}


TEST_F(EntitiesManagerTest, AddComponents_NewComponent_Lvalue_CopyConstructs)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    LifeTracker source{42};
    LifeStats::reset();
    manager.AddComponents(entity, source);

    EXPECT_EQ(LifeStats::copyCtor, 1);
    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(LifeStats::moveAssign, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 42);
}


TEST_F(EntitiesManagerTest, AddComponents_ExistingComponent_NoMigration_OverwritesInPlace)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(1);
    const auto entity = manager.Create<Entity>(prefab);

    LifeStats::reset();
    manager.AddComponents(entity, LifeTracker{99});

    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(LifeStats::moveAssign, 1);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 99);
    EXPECT_EQ(manager.size(), 1);
}


TEST_F(EntitiesManagerTest, AddComponents_ExistingComponent_Lvalue_CopyAssignsInPlace)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(1);
    const auto entity = manager.Create<Entity>(prefab);

    LifeTracker source{77};
    LifeStats::reset();
    manager.AddComponents(entity, source);

    EXPECT_EQ(LifeStats::copyAssign, 1);
    EXPECT_EQ(LifeStats::moveAssign, 0);
    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 77);
}


TEST_F(EntitiesManagerTest, AddComponents_PreservesExistingTrackedComponent_DuringMigration)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(5);
    const auto entity = manager.Create<Entity>(prefab);

    LifeStats::reset();
    manager.AddComponents(entity, Position2d{1.f, 2.f});

    EXPECT_EQ(LifeStats::moveCtor, 1);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(LifeStats::dtor, 1);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 5);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 1.f);
}


TEST_F(EntitiesManagerTest, AddComponents_MixedNewAndExisting_DuringMigration)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(1);
    prefab.AddComponent<Position2d>(0.f, 0.f);
    const auto entity = manager.Create<Entity>(prefab);

    LifeStats::reset();
    manager.AddComponents(entity, LifeTracker{9}, Position3d{1.f, 2.f, 3.f});

    EXPECT_EQ(LifeStats::moveCtor, 1);
    EXPECT_EQ(LifeStats::moveAssign, 1);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 9);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 0.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entity).z, 3.f);
}


TEST_F(EntitiesManagerTest, AddComponents_MultipleNewComponents_AtOnce)
{
    const auto entity = manager.Create<Entity>(CreateTestIdPrefab());

    manager.AddComponents(entity, Position2d{1.f, 2.f}, Position3d{4.f, 5.f, 6.f});

    EXPECT_NE(manager.TryGetComponent<TestId>(entity), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 1.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entity).z, 6.f);
}


TEST_F(EntitiesManagerTest, AddComponents_DeadEntity_NoOp)
{
    const Entity invalid{999, 999};
    manager.AddComponents(invalid, Position3d{});
    EXPECT_EQ(manager.size(), 0);

    const auto entity = manager.Create<Entity>(Create2DPrefab());
    manager.Destroy(entity);

    manager.AddComponents(entity, Position3d{});
    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, AddComponents_MigrationSwapRemove_KeepsOtherEntitiesValid)
{
    const auto a = manager.Create<Entity>(Create2DPrefab(1.f, 10.f));
    const auto b = manager.Create<Entity>(Create2DPrefab(2.f, 20.f));
    const auto c = manager.Create<Entity>(Create2DPrefab(3.f, 30.f));

    manager.AddComponents(b, Position3d{0.f, 0.f, 99.f});

    EXPECT_TRUE(manager.IsAlive(a));
    EXPECT_TRUE(manager.IsAlive(b));
    EXPECT_TRUE(manager.IsAlive(c));
    EXPECT_EQ(manager.size(), 3);

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(a).x, 1.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(b).x, 2.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).x, 3.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).y, 30.f);

    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(b).z, 99.f);
    EXPECT_EQ(manager.TryGetComponent<Position3d>(a), nullptr);
    EXPECT_EQ(manager.TryGetComponent<Position3d>(c), nullptr);
}


TEST_F(EntitiesManagerTest, AddComponents_ReusesExistingTargetArchetype)
{
    const auto e1 = manager.Create<Entity>(Create2DPrefab(1.f, 1.f));
    manager.AddComponents(e1, Position3d{1.f, 1.f, 1.f});

    const auto e2 = manager.Create<Entity>(CreateMixedPrefab());

    size_t count = 0;
    for (auto [p2d, p3d] : manager.view<Position2d, Position3d>())
    {
        (void)p2d; (void)p3d;
        ++count;
    }
    EXPECT_EQ(count, 2);
    EXPECT_TRUE(manager.IsAlive(e1));
    EXPECT_TRUE(manager.IsAlive(e2));
}


TEST_F(EntitiesManagerTest, AddComponents_ThenView_SeesEntityInBothViews)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab(4.f, 4.f));
    manager.AddComponents(entity, Position3d{});

    size_t oldView = 0;
    for (auto [p] : manager.view<Position2d>()) { (void)p; ++oldView; }

    size_t newView = 0;
    for (auto [p] : manager.view<Position3d>()) { (void)p; ++newView; }

    EXPECT_EQ(oldView, 1);
    EXPECT_EQ(newView, 1);
}


TEST_F(EntitiesManagerTest, AddComponents_RepeatedMigrations_GrowingArchetype)
{
    const auto entity = manager.Create<Entity>(CreateTestIdPrefab());
    manager.GetComponent<TestId>(entity).id = 7;

    manager.AddComponents(entity, PositionX{11.f});
    manager.AddComponents(entity, PositionY{22.f});
    manager.AddComponents(entity, PositionZ{33.f});

    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 7u);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionX>(entity).x, 11.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionY>(entity).y, 22.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionZ>(entity).z, 33.f);
    EXPECT_EQ(manager.size(), 1);
}


TEST_F(EntitiesManagerTest, AddComponents_OverwriteOnly_KeepsArchetypeAndLocation)
{
    auto prefab = CreateMixedPrefab();
    const auto entity = manager.Create<Entity>(prefab);

    manager.AddComponents(entity, Position2d{1.f, 2.f}, Position3d{3.f, 4.f, 5.f});

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 1.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).y, 2.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entity).z, 5.f);
    EXPECT_EQ(manager.size(), 1);
}


TEST_F(EntitiesManagerTest, AddComponents_Position3d_NoLeakAcrossMigration)
{
    const auto a = manager.Create<Entity>(Create2DPrefab());
    manager.AddComponents(a, Position3d{1.f, 2.f, 3.f});
    EXPECT_NE(manager.GetComponent<Position3d>(a).testLeaks, nullptr);

    const auto b = manager.Create<Entity>(Create2DPrefab());
    Position3d src{4.f, 5.f, 6.f};
    manager.AddComponents(b, src);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(b).z, 6.f);

    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(a).z, 3.f);
}


TEST_F(EntitiesManagerTest, AddComponents_ManyEntities_DataIntegrity)
{
    constexpr int N = 200;
    std::vector<Entity> entities;
    entities.reserve(N);

    for (int i = 0; i < N; ++i)
        entities.emplace_back(manager.Create<Entity>(Create2DPrefab(static_cast<float>(i), 0.f)));

    for (int i = 50; i < 150; ++i)
        manager.AddComponents(entities[i], Position3d{0.f, 0.f, static_cast<float>(i)});

    EXPECT_EQ(manager.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i)
    {
        ASSERT_TRUE(manager.IsAlive(entities[i]));
        EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entities[i]).x, static_cast<float>(i));

        if (i >= 50 && i < 150)
        {
            ASSERT_NE(manager.TryGetComponent<Position3d>(entities[i]), nullptr);
            EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entities[i]).z, static_cast<float>(i));
        }
        else
        {
            EXPECT_EQ(manager.TryGetComponent<Position3d>(entities[i]), nullptr);
        }
    }

    size_t migrated = 0;
    for (auto [p2d, p3d] : manager.view<Position2d, Position3d>()) { (void)p2d; (void)p3d; ++migrated; }
    EXPECT_EQ(migrated, 100u);
}


TEST_F(EntitiesManagerTest, AddComponents_AllComponentsBalanced_NoDanglingState)
{
    LifeStats::reset();
    {
        EntitiesManager local;
        const auto e = local.Create<Entity>(Create2DPrefab());
        local.AddComponents(e, LifeTracker{1});
        local.AddComponents(e, LifeTracker{2});
        local.AddComponents(e, Position3d{}, LifeTracker{3});
        EXPECT_EQ(local.GetComponent<LifeTracker>(e).value, 3);
    }

    EXPECT_LE(LifeStats::dtor, LifeStats::liveConstructions());
    EXPECT_GT(LifeStats::dtor, 0);
}


TEST_F(EntitiesManagerTest, RemoveComponents_RemovesComponent_MigratesArchetype)
{
    const auto entity = manager.Create<Entity>(CreateMixedPrefab()); // {Position2d, Position3d}

    manager.RemoveComponents<Position3d>(entity);

    EXPECT_TRUE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 1);
    EXPECT_EQ(manager.TryGetComponent<Position3d>(entity), nullptr);

    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 10.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).y, 20.f);
}


TEST_F(EntitiesManagerTest, RemoveComponents_NonexistentComponent_NoOp)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab(3.f, 4.f));

    manager.RemoveComponents<Position3d>(entity);

    EXPECT_TRUE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 1);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 3.f);
}


TEST_F(EntitiesManagerTest, RemoveComponents_MultipleAtOnce)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position2d>(1.f, 2.f);
    prefab.AddComponent<Position3d>();
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);

    manager.RemoveComponents<Position3d, TestId>(entity);

    EXPECT_NE(manager.TryGetComponent<Position2d>(entity), nullptr);
    EXPECT_EQ(manager.TryGetComponent<Position3d>(entity), nullptr);
    EXPECT_EQ(manager.TryGetComponent<TestId>(entity), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 1.f);
}


TEST_F(EntitiesManagerTest, RemoveComponents_PartiallyPresent_RemovesOnlyExisting)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position2d>(5.f, 6.f);
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);

    manager.RemoveComponents<Position3d, TestId>(entity);

    EXPECT_NE(manager.TryGetComponent<Position2d>(entity), nullptr);
    EXPECT_EQ(manager.TryGetComponent<TestId>(entity), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).y, 6.f);
}


TEST_F(EntitiesManagerTest, RemoveComponents_LastComponent_DestroysEntity)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    manager.RemoveComponents<Position2d>(entity);

    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, RemoveComponents_AllListedComponents_DestroysEntity)
{
    const auto entity = manager.Create<Entity>(CreateMixedPrefab());

    manager.RemoveComponents<Position2d, Position3d>(entity);

    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, RemoveComponents_DeadEntity_NoOp)
{
    const Entity invalid{999, 999};
    manager.RemoveComponents<Position2d>(invalid);
    EXPECT_EQ(manager.size(), 0);

    const auto entity = manager.Create<Entity>(Create2DPrefab());
    manager.Destroy(entity);

    manager.RemoveComponents<Position2d>(entity);
    EXPECT_FALSE(manager.IsAlive(entity));
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, RemoveComponents_DestructsRemovedComponent)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(5);
    prefab.AddComponent<Position2d>(0.f, 0.f);
    const auto entity = manager.Create<Entity>(prefab);

    LifeStats::reset();
    manager.RemoveComponents<LifeTracker>(entity);

    EXPECT_EQ(LifeStats::dtor, 1);
    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(manager.TryGetComponent<LifeTracker>(entity), nullptr);
    EXPECT_NE(manager.TryGetComponent<Position2d>(entity), nullptr);
}


TEST_F(EntitiesManagerTest, RemoveComponents_SwapRemove_KeepsOtherEntitiesValid)
{
    std::vector<Entity> entities;
    for (int i = 0; i < 3; ++i)
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(static_cast<float>(i), 0.f);
        prefab.AddComponent<Position3d>(0.f, 0.f, static_cast<float>(i));
        entities.emplace_back(manager.Create<Entity>(prefab));
    }

    manager.RemoveComponents<Position3d>(entities[1]);

    EXPECT_EQ(manager.size(), 3);
    for (int i = 0; i < 3; ++i)
    {
        ASSERT_TRUE(manager.IsAlive(entities[i]));
        EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entities[i]).x, static_cast<float>(i));
    }
    EXPECT_EQ(manager.TryGetComponent<Position3d>(entities[1]), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entities[0]).z, 0.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entities[2]).z, 2.f);
}


TEST_F(EntitiesManagerTest, RemoveComponents_ThenView)
{
    manager.Create<Entity>(CreateMixedPrefab());
    const auto entity = manager.Create<Entity>(CreateMixedPrefab());

    manager.RemoveComponents<Position3d>(entity);

    size_t both = 0;
    for (auto [p2d, p3d] : manager.view<Position2d, Position3d>()) { (void)p2d; (void)p3d; ++both; }
    EXPECT_EQ(both, 1);

    size_t twoD = 0;
    for (auto [p2d] : manager.view<Position2d>()) { (void)p2d; ++twoD; }
    EXPECT_EQ(twoD, 2);
}


TEST_F(EntitiesManagerTest, RemoveComponents_HeapComponent_FreesBuffer)
{
    const auto entity = manager.Create<Entity>(CreateMixedPrefab());

    manager.RemoveComponents<Position3d>(entity);

    EXPECT_EQ(manager.TryGetComponent<Position3d>(entity), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 10.f);

    manager.Destroy(entity);
    EXPECT_EQ(manager.size(), 0);
}


TEST_F(EntitiesManagerTest, AddThenRemove_RoundTripsArchetype)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab(7.f, 8.f));

    manager.AddComponents(entity, Position3d{1.f, 2.f, 3.f});
    EXPECT_NE(manager.TryGetComponent<Position3d>(entity), nullptr);

    manager.RemoveComponents<Position3d>(entity);

    EXPECT_EQ(manager.TryGetComponent<Position3d>(entity), nullptr);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 7.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).y, 8.f);

    const auto other = manager.Create<Entity>(CreateMixedPrefab());
    manager.AddComponents(entity, Position3d{4.f, 5.f, 6.f});

    size_t count = 0;
    for (auto [p2d, p3d] : manager.view<Position2d, Position3d>()) { (void)p2d; (void)p3d; ++count; }
    EXPECT_EQ(count, 2);
    EXPECT_TRUE(manager.IsAlive(other));
}


TEST_F(EntitiesManagerTest, RemoveComponents_ManyEntities_DataIntegrity)
{
    constexpr int N = 200;
    std::vector<Entity> entities;
    entities.reserve(N);

    for (int i = 0; i < N; ++i)
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(static_cast<float>(i), 0.f);
        prefab.AddComponent<TestId>();
        entities.emplace_back(manager.Create<Entity>(prefab));
        manager.GetComponent<TestId>(entities[i]).id = static_cast<unsigned int>(i);
    }

    for (int i = 50; i < 150; ++i)
        manager.RemoveComponents<TestId>(entities[i]);

    EXPECT_EQ(manager.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i)
    {
        ASSERT_TRUE(manager.IsAlive(entities[i]));
        EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entities[i]).x, static_cast<float>(i));

        if (i >= 50 && i < 150)
            EXPECT_EQ(manager.TryGetComponent<TestId>(entities[i]), nullptr);
        else
        {
            ASSERT_NE(manager.TryGetComponent<TestId>(entities[i]), nullptr);
            EXPECT_EQ(manager.GetComponent<TestId>(entities[i]).id, static_cast<unsigned int>(i));
        }
    }
}


TEST_F(EntitiesManagerTest, AddComponents_PreservedComponent_IsMovedOnce_NeverCopied)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(7);
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.AddComponents(entity, Position2d{1.f, 2.f});

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(manager.GetComponent<MoveTracker>(entity).value, 7);
}


TEST_F(EntitiesManagerTest, AddComponents_MultiplePreservedComponents_EachMovedOnce)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(1);
    prefab.AddComponent<Position2d>(3.f, 4.f);
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.AddComponents(entity, Position3d{5.f, 6.f, 7.f});

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 3.f);
}


TEST_F(EntitiesManagerTest, AddComponents_NewComponent_Rvalue_OneMove_NoCopy)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    LifeStats::reset();
    manager.AddComponents(entity, LifeTracker{42});

    EXPECT_EQ(LifeStats::moveCtor, 1);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(LifeStats::moveAssign, 0);
    EXPECT_EQ(manager.GetComponent<LifeTracker>(entity).value, 42);
}


TEST_F(EntitiesManagerTest, AddComponents_NewComponent_Lvalue_OneCopy_NoMove)
{
    const auto entity = manager.Create<Entity>(Create2DPrefab());

    LifeTracker source{42};
    LifeStats::reset();
    manager.AddComponents(entity, source);

    EXPECT_EQ(LifeStats::copyCtor, 1);
    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(LifeStats::copyAssign, 0);
    EXPECT_EQ(LifeStats::moveAssign, 0);
}


TEST_F(EntitiesManagerTest, AddComponents_OverwriteExisting_NoConstructors_OnlyAssignment)
{
    PrefabEntity prefab;
    prefab.AddComponent<LifeTracker>(1);
    const auto entity = manager.Create<Entity>(prefab);

    LifeStats::reset();
    manager.AddComponents(entity, LifeTracker{9});

    EXPECT_EQ(LifeStats::moveCtor, 0);
    EXPECT_EQ(LifeStats::copyCtor, 0);
    EXPECT_EQ(LifeStats::moveAssign, 1);
    EXPECT_EQ(LifeStats::copyAssign, 0);
}


TEST_F(EntitiesManagerTest, RemoveComponents_PreservedComponent_IsMovedOnce_NeverCopied)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(5);
    prefab.AddComponent<Position2d>(1.f, 2.f);
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.RemoveComponents<Position2d>(entity);

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(manager.GetComponent<MoveTracker>(entity).value, 5);
}


TEST_F(EntitiesManagerTest, RemoveComponents_DroppedComponent_NeverCopiedOrMoved)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(3);
    prefab.AddComponent<Position2d>();
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.RemoveComponents<MoveTracker>(entity);

    EXPECT_EQ(MoveTracker::moveCount, 0);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(manager.TryGetComponent<MoveTracker>(entity), nullptr);
}


TEST_F(EntitiesManagerTest, RemoveComponents_MultiplePreservedComponents_EachMovedOnce)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(8);
    prefab.AddComponent<Position2d>(1.f, 1.f);
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.RemoveComponents<TestId>(entity);

    EXPECT_EQ(MoveTracker::moveCount, 1);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(entity).x, 1.f);
}


TEST_F(EntitiesManagerTest, AddThenRemove_PreservedComponent_MovedOncePerMigration_NeverCopied)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(11);
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.AddComponents(entity, Position2d{1.f, 2.f});
    manager.RemoveComponents<Position2d>(entity);

    EXPECT_EQ(MoveTracker::moveCount, 2);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(manager.GetComponent<MoveTracker>(entity).value, 11);
}


TEST_F(EntitiesManagerTest, RemoveComponents_NonexistentComponent_NoConstructorsAtAll)
{
    PrefabEntity prefab;
    prefab.AddComponent<MoveTracker>(4);
    const auto entity = manager.Create<Entity>(prefab);

    MoveTracker::reset();
    manager.RemoveComponents<Position2d>(entity);

    EXPECT_EQ(MoveTracker::moveCount, 0);
    EXPECT_EQ(MoveTracker::copyCount, 0);
    EXPECT_EQ(manager.GetComponent<MoveTracker>(entity).value, 4);
}


TEST_F(EntitiesManagerTest, Teardown_DestructsEveryLiveComponent_HeapNoLeak)
{
    // Regression: destroying the manager must destruct every live component exactly once,
    // even when several heap-owning components share one archetype. Validated under ASan/LSan.
    for (int i = 0; i < 5; ++i)
        manager.Create<Entity>(CreateMixedPrefab()); // {Position2d, Position3d (owns a heap buffer)}

    // Include a migrated entity in the same archetype.
    const auto migrated = manager.Create<Entity>(Create2DPrefab());
    manager.AddComponents(migrated, Position3d{1.f, 2.f, 3.f});

    EXPECT_EQ(manager.size(), 6);
    // No explicit Destroy: the fixture's manager is destructed at the end of the test.
}


TEST_F(EntitiesManagerTest, OnlyNonTrivialComponentsRegisterDestructors)
{
    const auto& trivial = ComponentRegistrator::GetInfo(ComponentRegistrator::GetComponentId<Position2d>());
    EXPECT_EQ(trivial.destructor, nullptr);
    EXPECT_EQ(trivial.destroyRange, nullptr);

    const auto& tracked = ComponentRegistrator::GetInfo(ComponentRegistrator::GetComponentId<LifeTracker>());
    EXPECT_NE(tracked.destructor, nullptr);
    EXPECT_NE(tracked.destroyRange, nullptr);
}


TEST_F(EntitiesManagerTest, Teardown_BalancesFullAndPartialChunksAfterSwapRemove)
{
    LifeStats::reset();
    {
        EntitiesManager local;
        PrefabEntity prefab;
        prefab.AddComponent<LifeTracker>();
        prefab.AddComponent<Position2d>();
        const auto first = local.Create<Entity>(prefab);
        for (size_t i = 0; i < MAX_ENTITIES_IN_CHUNK + 2; ++i)
            local.Create<Entity>(prefab);

        local.Destroy(first);
        EXPECT_EQ(LifeStats::dtor, 2);
        local.Create<Entity>(prefab);
    }
    EXPECT_EQ(LifeStats::dtor, LifeStats::liveConstructions());
}


TEST_F(EntitiesManagerTest, Teardown_CallsDestructorForEveryLiveComponent)
{
    LifeStats::reset();
    {
        EntitiesManager local;
        for (int i = 0; i < 4; ++i)
        {
            PrefabEntity prefab;
            prefab.AddComponent<LifeTracker>(i);
            prefab.AddComponent<Position2d>();
            local.Create<Entity>(std::move(prefab));
        }
        // 4 live LifeTracker components remain in storage and are destructed on teardown.
    }

    // Balanced lifecycle: every constructed LifeTracker is destructed exactly once.
    EXPECT_EQ(LifeStats::dtor, LifeStats::liveConstructions());
    EXPECT_EQ(LifeStats::dtor, 8); // 4 moved into storage + 4 moved-from prefab temporaries
}


// ============================================ Migration value validity ===============================================
//
// These tests focus on the *correctness of the data* after an entity is migrated between archetypes (Add/Remove
// components) and after swap-remove relocates a neighbouring entity. Every value is re-fetched from the manager
// after the operation to ensure the move actually landed the bytes where later lookups expect them.


TEST_F(EntitiesManagerTest, Migration_AddComponent_AllFieldsValidAfterRefetch)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position2d>(11.f, 22.f);
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);
    manager.GetComponent<TestId>(entity).id = 123u;

    manager.AddComponents(entity, Position3d{4.f, 5.f, 6.f});

    // Re-fetch everything: preserved components must keep their exact values, new one must hold what we passed.
    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 123u);

    const auto& p2d = manager.GetComponent<Position2d>(entity);
    EXPECT_FLOAT_EQ(p2d.x, 11.f);
    EXPECT_FLOAT_EQ(p2d.y, 22.f);

    const auto& p3d = manager.GetComponent<Position3d>(entity);
    EXPECT_FLOAT_EQ(p3d.x, 4.f);
    EXPECT_FLOAT_EQ(p3d.y, 5.f);
    EXPECT_FLOAT_EQ(p3d.z, 6.f);
}


TEST_F(EntitiesManagerTest, Migration_RemoveComponent_RemainingFieldsValidAfterRefetch)
{
    PrefabEntity prefab;
    prefab.AddComponent<Position2d>(7.f, 8.f);
    prefab.AddComponent<Position3d>(1.f, 2.f, 3.f);
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);
    manager.GetComponent<TestId>(entity).id = 55u;

    manager.RemoveComponents<Position3d>(entity);

    EXPECT_EQ(manager.TryGetComponent<Position3d>(entity), nullptr);
    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 55u);

    const auto& p2d = manager.GetComponent<Position2d>(entity);
    EXPECT_FLOAT_EQ(p2d.x, 7.f);
    EXPECT_FLOAT_EQ(p2d.y, 8.f);
}


TEST_F(EntitiesManagerTest, Migration_SwapRemovedNeighbour_KeepsValidDataAndLocation)
{
    // Three entities share one archetype. Migrating the middle one swap-removes the *last* entity into the
    // middle's vacated slot inside the old storage. That relocated entity must still resolve to valid data.
    PrefabEntity pa; pa.AddComponent<Position2d>(1.f, 10.f); pa.AddComponent<TestId>();
    PrefabEntity pb; pb.AddComponent<Position2d>(2.f, 20.f); pb.AddComponent<TestId>();
    PrefabEntity pc; pc.AddComponent<Position2d>(3.f, 30.f); pc.AddComponent<TestId>();

    const auto a = manager.Create<Entity>(pa); manager.GetComponent<TestId>(a).id = 1u;
    const auto b = manager.Create<Entity>(pb); manager.GetComponent<TestId>(b).id = 2u;
    const auto c = manager.Create<Entity>(pc); manager.GetComponent<TestId>(c).id = 3u;

    manager.AddComponents(b, Position3d{0.f, 0.f, 99.f}); // b leaves -> c swap-removed into b's old slot

    EXPECT_TRUE(manager.IsAlive(a));
    EXPECT_TRUE(manager.IsAlive(b));
    EXPECT_TRUE(manager.IsAlive(c));

    // The relocated neighbour (c) must still expose its original, correct values.
    EXPECT_EQ(manager.GetComponent<TestId>(c).id, 3u);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).x, 3.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).y, 30.f);

    // The migrated entity (b) keeps preserved data and gains the new component.
    EXPECT_EQ(manager.GetComponent<TestId>(b).id, 2u);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(b).x, 2.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(b).z, 99.f);

    // Untouched entity (a) is unaffected.
    EXPECT_EQ(manager.GetComponent<TestId>(a).id, 1u);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(a).x, 1.f);
}


TEST_F(EntitiesManagerTest, Migration_ChainedAddThenRemove_ValuesSurviveEveryStep)
{
    PrefabEntity prefab;
    prefab.AddComponent<TestId>();
    const auto entity = manager.Create<Entity>(prefab);
    manager.GetComponent<TestId>(entity).id = 9u;

    manager.AddComponents(entity, PositionX{11.f});
    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 9u);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionX>(entity).x, 11.f);

    manager.AddComponents(entity, PositionY{22.f});
    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 9u);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionX>(entity).x, 11.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionY>(entity).y, 22.f);

    manager.RemoveComponents<PositionX>(entity);
    EXPECT_EQ(manager.TryGetComponent<PositionX>(entity), nullptr);
    EXPECT_EQ(manager.GetComponent<TestId>(entity).id, 9u);
    EXPECT_FLOAT_EQ(manager.GetComponent<PositionY>(entity).y, 22.f);
}


TEST_F(EntitiesManagerTest, Migration_InterleavedMigrations_PerEntityValuesStayCorrect)
{
    constexpr int N = 256;
    std::vector<Entity> entities;
    entities.reserve(N);

    for (int i = 0; i < N; ++i)
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(static_cast<float>(i), static_cast<float>(i) * 2.f);
        prefab.AddComponent<TestId>();
        entities.emplace_back(manager.Create<Entity>(prefab));
        manager.GetComponent<TestId>(entities[i]).id = static_cast<unsigned int>(i);
    }

    // Migrate a strided subset out (add Position3d), then migrate a different subset by removing TestId.
    for (int i = 0; i < N; i += 3)
        manager.AddComponents(entities[i], Position3d{0.f, 0.f, static_cast<float>(i)});

    for (int i = 1; i < N; i += 5)
        manager.RemoveComponents<TestId>(entities[i]);

    for (int i = 0; i < N; ++i)
    {
        ASSERT_TRUE(manager.IsAlive(entities[i]));

        const auto& p2d = manager.GetComponent<Position2d>(entities[i]);
        EXPECT_FLOAT_EQ(p2d.x, static_cast<float>(i));
        EXPECT_FLOAT_EQ(p2d.y, static_cast<float>(i) * 2.f);

        if (i % 3 == 0)
            EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(entities[i]).z, static_cast<float>(i));

        if (i % 5 == 1)
            EXPECT_EQ(manager.TryGetComponent<TestId>(entities[i]), nullptr);
        else
            EXPECT_EQ(manager.GetComponent<TestId>(entities[i]).id, static_cast<unsigned int>(i));
    }
}


// ====================================== ArchetypedChunks internal state checks =======================================
//
// These tests reach into the storage internals exposed via DEEP_TEST_PRIVATE_ACCESS / DEEP_TEST_PROTECTED_ACCESS
// and assert that the bookkeeping fields of ArchetypedChunks are updated correctly:
//   - m_chunksEntityCount   : alive count per chunk
//   - m_hasFreeEntityInChunk: which chunks still have free capacity
//   - m_localIndexToEntityId: local-slot -> Entity mapping (id + version; incl. swap-remove relocation)

class ArchetypedChunksStateTest : public ::testing::Test
{
protected:
    EntitiesManager manager;

    static PrefabEntity Make2D(float x = 0.f, float y = 0.f)
    {
        PrefabEntity prefab;
        prefab.AddComponent<Position2d>(x, y);
        return prefab;
    }

    [[nodiscard]] ArchetypedChunkEntityLocation locationOf(const Entity& e) const
    {
        return manager.m_entitiesLocationByEntityIndex[e.id];
    }

    [[nodiscard]] ArchetypedChunks& chunksOf(const Entity& e)
    {
        const auto [archetypeIndex, chunkEntityIndex] = manager.m_entitiesLocationByEntityIndex[e.id];
        return manager.m_storage.m_storageByArchetypeIndex[archetypeIndex];
    }
};


TEST_F(ArchetypedChunksStateTest, Create_TracksCount_FreeBit_AndMapping)
{
    std::vector<Entity> entities;
    entities.reserve(5);

    for (int i = 0; i < 5; ++i)
        entities.emplace_back(manager.Create<Entity>(Make2D(static_cast<float>(i), 0.f)));

    const ArchetypedChunks& chunks = chunksOf(entities[0]);

    ASSERT_FALSE(chunks.m_chunksEntityCount.empty());
    EXPECT_EQ(chunks.m_chunksEntityCount[0], 5u);

    // Plenty of room left in the single chunk.
    EXPECT_TRUE(chunks.m_hasFreeEntityInChunk.test(0));

    // Each freshly created entity occupies the next local slot in order.
    for (chunkEntityIndex_t i = 0; i < 5; ++i)
    {
        EXPECT_EQ(getChunkByEntityIndex(locationOf(entities[i]).chunkEntityIndex), 0u);
        EXPECT_EQ(getLocalEntityIndex(locationOf(entities[i]).chunkEntityIndex), i);
        EXPECT_EQ(chunks.m_localIndexToEntityId[0][i].id, entities[i].id);
        EXPECT_EQ(chunks.m_localIndexToEntityId[0][i].version, entities[i].version);
    }
}


TEST_F(ArchetypedChunksStateTest, DestroyMiddle_SwapRemoveUpdatesMappingAndCount)
{
    const auto a = manager.Create<Entity>(Make2D(1.f, 0.f)); // local 0
    const auto b = manager.Create<Entity>(Make2D(2.f, 0.f)); // local 1
    const auto c = manager.Create<Entity>(Make2D(3.f, 0.f)); // local 2

    ASSERT_EQ(getLocalEntityIndex(locationOf(b).chunkEntityIndex), 1u);
    ASSERT_EQ(getLocalEntityIndex(locationOf(c).chunkEntityIndex), 2u);

    manager.Destroy(b); // last entity (c) is swap-removed into b's slot (local 1)

    ArchetypedChunks& chunks = chunksOf(a);

    EXPECT_EQ(chunks.m_chunksEntityCount[0], 2u);
    EXPECT_TRUE(chunks.m_hasFreeEntityInChunk.test(0));

    // c now lives in the slot b used to occupy; the freed tail slot is cleared.
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][0].id, a.id);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][0].version, a.version);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][1].id, c.id);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][1].version, c.version);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][2], Entity{});

    // The manager-side location of c must follow the relocation.
    EXPECT_EQ(getLocalEntityIndex(locationOf(c).chunkEntityIndex), 1u);

    // Data is still correct after the swap-remove move.
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).x, 3.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(a).x, 1.f);
}


TEST_F(ArchetypedChunksStateTest, DestroyLast_NoSwapRemove_OnlyClearsTail)
{
    const auto a = manager.Create<Entity>(Make2D(1.f, 0.f)); // local 0
    const auto b = manager.Create<Entity>(Make2D(2.f, 0.f)); // local 1

    manager.Destroy(b); // b is the last slot -> no relocation

    const ArchetypedChunks& chunks = chunksOf(a);

    EXPECT_EQ(chunks.m_chunksEntityCount[0], 1u);
    EXPECT_TRUE(chunks.m_hasFreeEntityInChunk.test(0));
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][0].id, a.id);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][0].version, a.version);
    EXPECT_EQ(chunks.m_localIndexToEntityId[0][1], Entity{});

    EXPECT_TRUE(manager.IsAlive(a));
    EXPECT_FALSE(manager.IsAlive(b));
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(a).x, 1.f);
}


TEST_F(ArchetypedChunksStateTest, AllocateChunk_CreatesOnlyDataColumnsAndReusesBuffers)
{
    const auto position = ComponentRegistrator::GetComponentId<Position2d>();
    const auto health = ComponentRegistrator::GetComponentId<Health>();
    const auto frozen = ComponentRegistrator::GetComponentId<Frozen>();
    ArchetypedChunks chunks(Archetype::GetArchetype<Position2d, Health, Frozen>());
    const auto& columns = chunks.m_chunksByComponentId;
    ASSERT_EQ(columns[position].size(), 1u);
    ASSERT_EQ(columns[health].size(), 1u);
    EXPECT_TRUE(columns[frozen].empty());

    const auto* firstPosition = columns[position][0].get();
    const auto* firstHealth = columns[health][0].get();
    ASSERT_NE(firstPosition, nullptr);
    ASSERT_NE(firstHealth, nullptr);

    PrefabEntity prefab;
    prefab.AddComponent<Position2d>();
    prefab.AddComponent<Health>();
    prefab.AddTag<Frozen>();
    for (chunkEntityIndex_t i = 0; i <= MAX_ENTITIES_IN_CHUNK; ++i)
        chunks.Create(prefab, Entity{i + 1, 1});

    EXPECT_EQ(chunks.GetComponentData(1, position, sizeof(Position2d)), firstPosition + sizeof(Position2d));
    EXPECT_EQ(std::as_const(chunks).GetComponentData(1, health, sizeof(Health)), firstHealth + sizeof(Health));
    EXPECT_EQ(chunks.TryGetComponent<Frozen>(1), nullptr);
#ifndef NDEBUG
    EXPECT_DEATH_IF_SUPPORTED((void)chunks.GetComponentData(1, frozen, sizeof(Frozen)), "");
    EXPECT_DEATH_IF_SUPPORTED((void)std::as_const(chunks).GetComponentData(1, frozen, sizeof(Frozen)), "");
#endif
    EXPECT_EQ(chunks.GetComponentData(1, ComponentRegistrator::GetComponentId<Position3d>(), sizeof(Position3d)), nullptr);
    EXPECT_EQ(std::as_const(chunks).GetComponentData(1, MAX_COMPONENT_ID, sizeof(Health)), nullptr);
    ASSERT_EQ(columns[position].size(), 2u);
    ASSERT_EQ(columns[health].size(), 2u);
    EXPECT_NE(columns[position][1], nullptr);
    EXPECT_NE(columns[health][1], nullptr);
    EXPECT_TRUE(columns[frozen].empty());

    (void)chunks.Destroy(MAX_ENTITIES_IN_CHUNK - 1);
    EXPECT_EQ(chunks.Create(prefab, Entity{MAX_ENTITIES_IN_CHUNK, 2}), MAX_ENTITIES_IN_CHUNK - 1);
    EXPECT_EQ(columns[position][0].get(), firstPosition);
    EXPECT_EQ(columns[health][0].get(), firstHealth);
}


TEST_F(ArchetypedChunksStateTest, FillChunk_ResetsFreeBit_AndAllocatesSecondChunk)
{
    std::vector<Entity> entities;
    entities.reserve(MAX_ENTITIES_IN_CHUNK + 1);

    for (chunkEntityIndex_t i = 0; i < MAX_ENTITIES_IN_CHUNK; ++i)
        entities.emplace_back(manager.Create<Entity>(Make2D(static_cast<float>(i), 0.f)));

    {
        ArchetypedChunks& chunks = chunksOf(entities[0]);
        ASSERT_EQ(chunks.m_chunksEntityCount.size(), 1u);
        EXPECT_EQ(chunks.m_chunksEntityCount[0], MAX_ENTITIES_IN_CHUNK);
        // A full chunk must no longer be advertised as having free capacity.
        EXPECT_FALSE(chunks.m_hasFreeEntityInChunk.test(0));
    }

    // One more entity forces allocation of a brand-new chunk.
    const auto overflow = manager.Create<Entity>(Make2D(123.f, 0.f));

    ArchetypedChunks& chunks = chunksOf(overflow);
    ASSERT_EQ(chunks.m_chunksEntityCount.size(), 2u);
    EXPECT_EQ(chunks.m_chunksEntityCount[1], 1u);
    EXPECT_FALSE(chunks.m_hasFreeEntityInChunk.test(0));
    EXPECT_TRUE(chunks.m_hasFreeEntityInChunk.test(1));

    EXPECT_EQ(getChunkByEntityIndex(locationOf(overflow).chunkEntityIndex), 1u);
    EXPECT_EQ(getLocalEntityIndex(locationOf(overflow).chunkEntityIndex), 0u);
    EXPECT_EQ(chunks.m_localIndexToEntityId[1][0].id, overflow.id);
    EXPECT_EQ(chunks.m_localIndexToEntityId[1][0].version, overflow.version);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(overflow).x, 123.f);
}


TEST_F(ArchetypedChunksStateTest, Migration_UpdatesBothSourceAndDestinationChunkState)
{
    const auto a = manager.Create<Entity>(Make2D(1.f, 0.f)); // source local 0
    const auto b = manager.Create<Entity>(Make2D(2.f, 0.f)); // source local 1
    const auto c = manager.Create<Entity>(Make2D(3.f, 0.f)); // source local 2

    manager.AddComponents(b, Position3d{0.f, 0.f, 7.f}); // b migrates out; c swap-removed into local 1

    // --- Source archetype ({Position2d}) bookkeeping ---
    ArchetypedChunks& source = chunksOf(a);
    EXPECT_EQ(source.m_chunksEntityCount[0], 2u);
    EXPECT_TRUE(source.m_hasFreeEntityInChunk.test(0));
    EXPECT_EQ(source.m_localIndexToEntityId[0][0].id, a.id);
    EXPECT_EQ(source.m_localIndexToEntityId[0][0].version, a.version);
    EXPECT_EQ(source.m_localIndexToEntityId[0][1].id, c.id);            // c relocated here
    EXPECT_EQ(source.m_localIndexToEntityId[0][1].version, c.version);
    EXPECT_EQ(source.m_localIndexToEntityId[0][2], Entity{});
    EXPECT_EQ(getLocalEntityIndex(locationOf(c).chunkEntityIndex), 1u);

    // --- Destination archetype ({Position2d, Position3d}) bookkeeping ---
    ArchetypedChunks& dest = chunksOf(b);
    EXPECT_EQ(dest.m_chunksEntityCount[0], 1u);
    EXPECT_TRUE(dest.m_hasFreeEntityInChunk.test(0));
    EXPECT_EQ(dest.m_localIndexToEntityId[0][0].id, b.id);
    EXPECT_EQ(dest.m_localIndexToEntityId[0][0].version, b.version);
    EXPECT_EQ(getChunkByEntityIndex(locationOf(b).chunkEntityIndex), 0u);
    EXPECT_EQ(getLocalEntityIndex(locationOf(b).chunkEntityIndex), 0u);

    // Data integrity across the migration.
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(b).x, 2.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position3d>(b).z, 7.f);
    EXPECT_FLOAT_EQ(manager.GetComponent<Position2d>(c).x, 3.f);
}
