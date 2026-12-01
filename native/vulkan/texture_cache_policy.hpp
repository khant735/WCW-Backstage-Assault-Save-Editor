#pragma once
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <limits>

namespace wcw {
constexpr uint64_t MiB=1024ull*1024;
struct HeapBudget { uint64_t budget, usage; };
inline HeapBudget queryHeap(VkPhysicalDevice gpu,uint32_t heap,bool budgetSupported){
 VkPhysicalDeviceMemoryBudgetPropertiesEXT b{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
 VkPhysicalDeviceMemoryProperties2 p{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
 if(budgetSupported)p.pNext=&b;
 vkGetPhysicalDeviceMemoryProperties2(gpu,&p);
 if(heap>=p.memoryProperties.memoryHeapCount)return {0,0};
 // Without live budget information, do not admit additional allocations.
 return budgetSupported?HeapBudget{b.heapBudget[heap],b.heapUsage[heap]}:HeapBudget{0,0};
}
struct CacheEntry {
 uint64_t id, allocationBytes, lastUse;
 uint32_t heap;
 bool pinned;
 uint64_t lastSubmission;
};
struct CachePlan { bool admitted=false; std::vector<uint64_t> evict; };
inline CachePlan planAdmission(const std::vector<CacheEntry>& entries,uint32_t heap,
 HeapBudget live,uint64_t requested,uint64_t completedSubmission,
 uint64_t ceiling=2048*MiB,uint64_t reserve=1024*MiB){
 ceiling=std::min(ceiling,6144*MiB);
 CachePlan result;
 if(!requested||requested>ceiling||live.budget<=reserve)return result;
 uint64_t used=0;
 for(const auto& e:entries){if(e.allocationBytes>std::numeric_limits<uint64_t>::max()-used)return result;used+=e.allocationBytes;}
 uint64_t projected=live.usage;
 auto fits=[&](){return used<=ceiling-requested && requested<=live.budget-reserve && projected<=live.budget-reserve-requested;};
 if(fits()){result.admitted=true;return result;}
 std::vector<CacheEntry> candidates;
 for(const auto& e:entries)if(!e.pinned&&e.lastSubmission<=completedSubmission)candidates.push_back(e);
 std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.lastUse==b.lastUse?a.id<b.id:a.lastUse<b.lastUse;});
 for(const auto& e:candidates){
  result.evict.push_back(e.id);used-=e.allocationBytes;
  if(e.heap==heap)projected-=std::min(projected,e.allocationBytes);
  if(fits()){result.admitted=true;return result;}
 }
 result.evict.clear();return result;
}
// Caller must destroy only completed, unpinned resources, then query the
// live budget again before allocating. A plan is not an allocation guarantee.
}
