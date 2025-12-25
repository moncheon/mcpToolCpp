/**
 * @file calculator_example.cpp
 * @brief Calculator Class Registration Example
 *
 * Demonstrates:
 * - Registering a class with MCP_REGISTER_CLASS
 * - Exposing class methods as tools
 * - Registering instances for remote invocation
 * - Interface implementation pattern
 *
 * Usage:
 *   ./mcp_calculator_example
 *
 * Example MCP calls:
 *   tools/call: { "name": "Calculator.add", "arguments": { "_instance": "calc", "a": 5, "b": 3 } }
 */

#include <mcp/MCP.h>
#include <iostream>
#include <cmath>
#include <csignal>

// Forward declaration
mcp::Server* g_server = nullptr;

void signalHandler(int) {
    if (g_server) g_server->stop();
}

// =============================================================================
// Calculator Interface (for demonstration)
// =============================================================================

class ICalculator {
public:
    virtual ~ICalculator() = default;
    virtual double add(double a, double b) = 0;
    virtual double subtract(double a, double b) = 0;
    virtual double multiply(double a, double b) = 0;
    virtual double divide(double a, double b) = 0;
};

// =============================================================================
// Basic Calculator Implementation
// =============================================================================

class Calculator : public ICalculator {
public:
    // Basic operations
    double add(double a, double b) override {
        lastResult_ = a + b;
        return lastResult_;
    }

    double subtract(double a, double b) override {
        lastResult_ = a - b;
        return lastResult_;
    }

    double multiply(double a, double b) override {
        lastResult_ = a * b;
        return lastResult_;
    }

    double divide(double a, double b) override {
        if (b == 0) {
            throw std::runtime_error("Division by zero");
        }
        lastResult_ = a / b;
        return lastResult_;
    }

    // Additional methods
    double power(double base, double exponent) {
        lastResult_ = std::pow(base, exponent);
        return lastResult_;
    }

    double sqrt(double value) {
        if (value < 0) {
            throw std::runtime_error("Cannot compute square root of negative number");
        }
        lastResult_ = std::sqrt(value);
        return lastResult_;
    }

    double getLastResult() const {
        return lastResult_;
    }

    void clear() {
        lastResult_ = 0;
    }

    std::string getHistory() const {
        return "Last result: " + std::to_string(lastResult_);
    }

private:
    double lastResult_ = 0;
};

// Register Calculator class with all its methods
MCP_REGISTER_CLASS(Calculator,
    .description("A calculator class with basic and advanced operations")
    .implements("ICalculator")
    .method("add", &Calculator::add, "Add two numbers", MCP_PARAMS("a", "b"))
    .method("subtract", &Calculator::subtract, "Subtract b from a", MCP_PARAMS("a", "b"))
    .method("multiply", &Calculator::multiply, "Multiply two numbers", MCP_PARAMS("a", "b"))
    .method("divide", &Calculator::divide, "Divide a by b", MCP_PARAMS("a", "b"))
    .method("power", &Calculator::power, "Raise base to exponent", MCP_PARAMS("base", "exponent"))
    .method("sqrt", &Calculator::sqrt, "Compute square root", MCP_PARAMS("value"))
    .method("getLastResult", &Calculator::getLastResult, "Get the last computed result")
    .method("clear", &Calculator::clear, "Clear the last result")
    .method("getHistory", &Calculator::getHistory, "Get calculation history")
);

// =============================================================================
// Scientific Calculator (extends Calculator)
// =============================================================================

class ScientificCalculator : public Calculator {
public:
    double sin(double angle) {
        return std::sin(angle);
    }

    double cos(double angle) {
        return std::cos(angle);
    }

    double tan(double angle) {
        return std::tan(angle);
    }

    double log(double value) {
        if (value <= 0) {
            throw std::runtime_error("Logarithm of non-positive number");
        }
        return std::log(value);
    }

    double log10(double value) {
        if (value <= 0) {
            throw std::runtime_error("Logarithm of non-positive number");
        }
        return std::log10(value);
    }

    double exp(double value) {
        return std::exp(value);
    }

    double factorial(int n) {
        if (n < 0) {
            throw std::runtime_error("Factorial of negative number");
        }
        double result = 1;
        for (int i = 2; i <= n; ++i) {
            result *= i;
        }
        return result;
    }
};

MCP_REGISTER_CLASS(ScientificCalculator,
    .description("Scientific calculator with trigonometric and logarithmic functions")
    .baseClass<Calculator>()
    .method("sin", &ScientificCalculator::sin, "Compute sine (radians)", MCP_PARAMS("angle"))
    .method("cos", &ScientificCalculator::cos, "Compute cosine (radians)", MCP_PARAMS("angle"))
    .method("tan", &ScientificCalculator::tan, "Compute tangent (radians)", MCP_PARAMS("angle"))
    .method("log", &ScientificCalculator::log, "Compute natural logarithm", MCP_PARAMS("value"))
    .method("log10", &ScientificCalculator::log10, "Compute base-10 logarithm", MCP_PARAMS("value"))
    .method("exp", &ScientificCalculator::exp, "Compute e^x", MCP_PARAMS("value"))
    .method("factorial", &ScientificCalculator::factorial, "Compute factorial", MCP_PARAMS("n"))
);

// =============================================================================
// Main
// =============================================================================

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // Create calculator instances
    Calculator basicCalc;
    ScientificCalculator sciCalc;

    // Configure server
    mcp::ServerConfig config;
    config.name = "MCP Calculator Server";
    config.version = "1.0.0";
    config.port = 8765;
    config.enableTcp = true;
    config.enableLogging = true;

    // Parse arguments
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--port" && i + 1 < argc) {
            config.port = std::stoi(argv[++i]);
        }
    }

    // Create server and register instances
    mcp::Server server(config);
    g_server = &server;

    // Register instances - these can be invoked via MCP
    server.registerInstance("calc", &basicCalc);
    server.registerInstance("scientific", &sciCalc);

    std::cout << "Calculator MCP Server" << std::endl;
    std::cout << "=====================" << std::endl;
    std::cout << "Port: " << config.port << std::endl;
    std::cout << "\nRegistered instances:" << std::endl;
    std::cout << "  - calc (Calculator)" << std::endl;
    std::cout << "  - scientific (ScientificCalculator)" << std::endl;
    std::cout << "\nExample calls:" << std::endl;
    std::cout << "  Calculator.add with _instance='calc', a=5, b=3" << std::endl;
    std::cout << "  ScientificCalculator.sin with _instance='scientific', angle=1.57" << std::endl;
    std::cout << "\nPress Ctrl+C to stop\n" << std::endl;

    server.run();

    return 0;
}
