cmake_minimum_required(VERSION 3.14)

# Basic server example
add_executable(mcp_server_example
    server_example.cpp
)
target_link_libraries(mcp_server_example PRIVATE mcp)

# Calculator example with class registration
add_executable(mcp_calculator_example
    calculator_example.cpp
)
target_link_libraries(mcp_calculator_example PRIVATE mcp)

# STDIO transport example
add_executable(mcp_stdio_example
    stdio_example.cpp
)
target_link_libraries(mcp_stdio_example PRIVATE mcp)
