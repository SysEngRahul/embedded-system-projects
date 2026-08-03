#include <sdbusplus/bus.hpp>

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <variant>

class InventoryHealthMonitor
{
private:

    sdbusplus::bus_t& bus;

public:

    InventoryHealthMonitor(sdbusplus::bus_t& b)
        : bus(b)
    {
    }

    std::vector<std::string> getSubTree(
        const std::string& root,
        const std::vector<std::string>& interfaces)
    {
        auto method =
            bus.new_method_call(
                "xyz.openbmc_project.ObjectMapper",
                "/xyz/openbmc_project/object_mapper",
                "xyz.openbmc_project.ObjectMapper",
                "GetSubTreePaths");

        method.append(root, 0, interfaces);

        auto reply = bus.call(method);

        std::vector<std::string> paths;

        reply.read(paths);

        return paths;
    }

    std::string getService(const std::string& path)
    {
        auto method =
            bus.new_method_call(
                "xyz.openbmc_project.ObjectMapper",
                "/xyz/openbmc_project/object_mapper",
                "xyz.openbmc_project.ObjectMapper",
                "GetObject");

        std::vector<std::string> interfaces;

        method.append(path, interfaces);

        auto reply = bus.call(method);

        std::map<
            std::string,
            std::vector<std::string>> services;

        reply.read(services);

        if (!services.empty())
        {
            return services.begin()->first;
        }

        return "";
    }

    template<typename T>
    T getProperty(
        const std::string& service,
        const std::string& path,
        const std::string& interface,
        const std::string& property)
    {
        auto method =
            bus.new_method_call(
                service.c_str(),
                path.c_str(),
                "org.freedesktop.DBus.Properties",
                "Get");

        method.append(interface, property);

        auto reply = bus.call(method);

        std::variant<T> value;

        reply.read(value);

        return std::get<T>(value);
    }

    template<typename T>
    bool tryProperty(
        const std::string& service,
        const std::string& path,
        const std::string& interface,
        const std::string& property,
        T& value)
    {
        try
        {
            value = getProperty<T>(
                service,
                path,
                interface,
                property);

            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    void run()
    {
        auto inventory =
            getSubTree(
                "/xyz/openbmc_project/inventory",
                {});

        std::cout
            << "\n=============================================\n";

        std::cout
            << "        INVENTORY HEALTH MONITOR\n";

        std::cout
            << "=============================================\n\n";

        int presentCount = 0;

        for (const auto& obj : inventory)
        {
            std::string service = getService(obj);

            bool present = false;

            std::string pretty;

            std::string manufacturer;

            std::string model;

            bool hasPresent =
                tryProperty<bool>(
                    service,
                    obj,
                    "xyz.openbmc_project.Inventory.Item",
                    "Present",
                    present);

            tryProperty<std::string>(
                service,
                obj,
                "xyz.openbmc_project.Inventory.Decorator.Asset",
                "PrettyName",
                pretty);

            tryProperty<std::string>(
                service,
                obj,
                "xyz.openbmc_project.Inventory.Decorator.Asset",
                "Manufacturer",
                manufacturer);

            tryProperty<std::string>(
                service,
                obj,
                "xyz.openbmc_project.Inventory.Decorator.Asset",
                "Model",
                model);

            if (hasPresent && present)
            {
                presentCount++;
            }

            std::cout
                << "-------------------------------------\n";

            std::cout
                << "Object : "
                << obj
                << "\n";

            if (!pretty.empty())
                std::cout
                    << "Pretty Name  : "
                    << pretty
                    << "\n";

            if (!manufacturer.empty())
                std::cout
                    << "Manufacturer : "
                    << manufacturer
                    << "\n";

            if (!model.empty())
                std::cout
                    << "Model        : "
                    << model
                    << "\n";

            if (hasPresent)
            {
                std::cout
                    << "Present      : "
                    << (present ? "Yes" : "No")
                    << "\n";
            }
        }

        std::cout
            << "\n=============================================\n";

        std::cout
            << "Inventory Objects : "
            << inventory.size()
            << "\n";

        std::cout
            << "Present Devices   : "
            << presentCount
            << "\n";

        std::cout
            << "=============================================\n";
    }
};

int main()
{
    try
    {
        auto bus =
            sdbusplus::bus::new_default();

        InventoryHealthMonitor monitor(bus);

        monitor.run();
    }
    catch (const std::exception& e)
    {
        std::cout
            << "Exception : "
            << e.what()
            << "\n";
    }

    return 0;
}
