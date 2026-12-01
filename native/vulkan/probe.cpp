#include <vulkan/vulkan.h>
#include <cstdio>
#include <cstring>
#include <vector>
int main() {
    uint32_t version=VK_API_VERSION_1_0;
    auto enumerateVersion=reinterpret_cast<PFN_vkEnumerateInstanceVersion>(vkGetInstanceProcAddr(nullptr,"vkEnumerateInstanceVersion"));
    if(enumerateVersion && enumerateVersion(&version)!=VK_SUCCESS) return 1;
    if(version<VK_API_VERSION_1_1){std::puts("Vulkan 1.1 loader required");return 2;}
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName="WCW Save Editor Probe";app.apiVersion=VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&app;
    VkInstance instance{};
    if(vkCreateInstance(&ci,nullptr,&instance)!=VK_SUCCESS){std::puts("Instance creation failed");return 3;}
    uint32_t count=0;
    if(vkEnumeratePhysicalDevices(instance,&count,nullptr)!=VK_SUCCESS || !count){vkDestroyInstance(instance,nullptr);return 4;}
    std::vector<VkPhysicalDevice> devices(count);
    if(vkEnumeratePhysicalDevices(instance,&count,devices.data())!=VK_SUCCESS){vkDestroyInstance(instance,nullptr);return 5;}
    bool suitable=false;
    for(auto device:devices){
        VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(device,&p);
        VkPhysicalDeviceFeatures f{};vkGetPhysicalDeviceFeatures(device,&f);
        uint32_t n=0;vkGetPhysicalDeviceQueueFamilyProperties(device,&n,nullptr);
        std::vector<VkQueueFamilyProperties> queues(n);vkGetPhysicalDeviceQueueFamilyProperties(device,&n,queues.data());
        bool graphics=false;for(auto q:queues)if(q.queueCount && (q.queueFlags&VK_QUEUE_GRAPHICS_BIT))graphics=true;
        uint32_t e=0;bool budget=false;
        if(vkEnumerateDeviceExtensionProperties(device,nullptr,&e,nullptr)==VK_SUCCESS){
            std::vector<VkExtensionProperties> extensions(e);
            if(vkEnumerateDeviceExtensionProperties(device,nullptr,&e,extensions.data())==VK_SUCCESS)
                for(auto x:extensions)if(!std::strcmp(x.extensionName,VK_EXT_MEMORY_BUDGET_EXTENSION_NAME))budget=true;
        }
        VkPhysicalDeviceMemoryBudgetPropertiesEXT b{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
        VkPhysicalDeviceMemoryProperties2 m{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};m.pNext=budget?&b:nullptr;
        vkGetPhysicalDeviceMemoryProperties2(device,&m);
        std::printf("Device: %s\nAPI: %u.%u.%u\nGraphics queue: %s\nMax texture dimension: %u\nAnisotropy: %s\nMemory budget extension: %s\n",p.deviceName,VK_VERSION_MAJOR(p.apiVersion),VK_VERSION_MINOR(p.apiVersion),VK_VERSION_PATCH(p.apiVersion),graphics?"yes":"no",p.limits.maxImageDimension2D,f.samplerAnisotropy?"yes":"no",budget?"yes":"no");
        for(uint32_t i=0;i<m.memoryProperties.memoryHeapCount;++i){
            auto h=m.memoryProperties.memoryHeaps[i];
            std::printf("Heap %u: %llu MiB (%s)",i,(unsigned long long)(h.size>>20),(h.flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)?"device local":"other");
            if(budget)std::printf(", budget %llu MiB, usage %llu MiB",(unsigned long long)(b.heapBudget[i]>>20),(unsigned long long)(b.heapUsage[i]>>20));
            std::puts("");
        }
        suitable |= graphics && p.apiVersion>=VK_API_VERSION_1_1;
    }
    vkDestroyInstance(instance,nullptr);
    return suitable?0:6;
}
