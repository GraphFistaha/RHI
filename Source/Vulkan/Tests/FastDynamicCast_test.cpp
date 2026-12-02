// Exercise the optimized helper even when the test target uses a Debug configuration.
#ifndef RHI_FAST_DYNAMIC_CAST
#define RHI_FAST_DYNAMIC_CAST
#endif
#include <Private/FastDynamicCast.hpp>

#include <catch2/catch_test_macros.hpp>

namespace
{
/// @brief Public-facing interface used to test sibling-interface conversion.
struct PublicResource
{
  virtual ~PublicResource() = default;
};

/// @brief Backend interface implemented alongside the public interface.
struct InternalResource
{
  virtual ~InternalResource() = default;
};

/// @brief Concrete resource exposing both interfaces.
struct Resource final : PublicResource, InternalResource
{
};
} // namespace

TEST_CASE("Optimized shared casts support sibling interfaces", "[casting]")
{
  std::shared_ptr<PublicResource> resource = std::make_shared<Resource>();
  const std::weak_ptr<PublicResource> owner = resource;
  auto internal = RHI::FastDynamicCast<InternalResource>(resource);
  REQUIRE(internal);
  REQUIRE_FALSE(resource.owner_before(internal));
  REQUIRE_FALSE(internal.owner_before(resource));
  resource.reset();
  REQUIRE_FALSE(owner.expired());
  internal.reset();
  REQUIRE(owner.expired());

  REQUIRE_FALSE(RHI::FastDynamicCast<InternalResource>(std::make_shared<PublicResource>()));
  REQUIRE_FALSE(RHI::FastDynamicCast<InternalResource>(std::shared_ptr<PublicResource>{}));
  REQUIRE(RHI::FastDynamicCast<Resource>(std::shared_ptr<PublicResource>(std::make_shared<Resource>())));
}
