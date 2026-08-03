#include <sdbusplus/bus.hpp>

#include <iostream>
#include <map>
#include <string>
#include <variant>
#include <vector>

class OpenBMCDashboard
{
private:
    sdbusplus::bus_t& bus;

public:
    OpenBMCDashboard(sdbusplus::bus_t& b)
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

        method.append(
            root,
            0,
            interfaces);

        auto reply = bus.call(method);

        std::vector<std::string> paths;
        reply.read(paths);

        return paths;
    }

    std::string getService(
        const std::string& path)
    {
        auto mapper =
            bus.new_method_call(
                "xyz.openbmc_project.ObjectMapper",
                "/xyz/openbmc_project/object_mapper",
                "xyz.openbmc_project.ObjectMapper",
                "GetObject");

        std::vector<std::string> interfaces;

        mapper.append(path, interfaces);

        auto reply = bus.call(mapper);

        std::map<
            std::string,
            std::vector<std::string>>
            services;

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

        method.append(
            interface,
            property);

        auto reply = bus.call(method);

        std::variant<T> value;

        reply.read(value);

        return std::get<T>(value);
    }

    void printSensorSummary()
    {
        auto sensors =
            getSubTree(
                "/xyz/openbmc_project/sensors",
                {
                    "xyz.openbmc_project.Sensor.Value"
                });

        std::cout
            << "\n=========================\n"
            << "SENSOR SUMMARY\n"
            << "=========================\n\n";

        for (const auto& sensor : sensors)
        {
            try
            {
                auto service =
                    getService(sensor);

                double value =
                    getProperty<double>(
                        service,
                        sensor,
                        "xyz.openbmc_project.Sensor.Value",
                        "Value");

                std::string unit =
                    getProperty<std::string>(
                        service,
                        sensor,
                        "xyz.openbmc_project.Sensor.Value",
                        "Unit");

                auto pos =
                    sensor.find_last_of('/');

                std::string name =
                    sensor.substr(pos + 1);

                std::cout
                    << name
                    << "\t"
                    << value
                    << "\t"
                    << unit
                    << "\n";
            }
            catch (...)
            {
            }
        }
    }

    void printInventorySummary(
        const std::vector<std::string>& inventory)
    {
        std::cout
            << "\n=========================\n"
            << "INVENTORY SUMMARY\n"
            << "=========================\n\n";

        for (const auto& item : inventory)
        {
            auto pos =
                item.find_last_of('/');

            std::string name =
                item.substr(pos + 1);

            std::cout
                << name
                << "\n";
        }
    }

    void printSoftwareSummary(
        const std::vector<std::string>& software)
    {
        std::cout
            << "\n=========================\n"
            << "SOFTWARE SUMMARY\n"
            << "=========================\n\n";

        for (const auto& item : software)
        {
            auto pos =
                item.find_last_of('/');

            std::string name =
                item.substr(pos + 1);

            std::cout
                << name
                << "\n";
        }
    }

    void run()
    {
        auto software =
            getSubTree(
                "/xyz/openbmc_project/software",
                {});

        auto inventory =
            getSubTree(
                "/xyz/openbmc_project/inventory",
                {});

        auto sensors =
            getSubTree(
                "/xyz/openbmc_project/sensors",
                {
                    "xyz.openbmc_project.Sensor.Value"
                });

        std::cout
            << "\n=========================\n"
            << "OPENBMC DASHBOARD\n"
            << "=========================\n\n";

        std::cout
            << "Software Images : "
            << software.size()
            << "\n";

        std::cout
            << "Inventory Items : "
            << inventory.size()
            << "\n";

        std::cout
            << "Sensors         : "
            << sensors.size()
            << "\n";

        printSensorSummary();

        printInventorySummary(inventory);

        printSoftwareSummary(software);

        std::cout
            << "\n=========================\n";
    }
};

int main()
{
    try
    {
        auto bus =
            sdbusplus::bus::new_default();

        OpenBMCDashboard dashboard(bus);

        dashboard.run();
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

