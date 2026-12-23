engine_create_application(${EXAMPLE_NAME}
    src/sandbox_app.cpp
)

set(EXAMPLE_ASSETS
    assets/test.png
    assets/font.otf
    assets/font.license.txt # license text, not a game asset.
)

# Adds engine-level warnings and compile definitions
engine_add_module(${EXAMPLE_NAME})

# Copy all assets after build
engine_add_assets(${EXAMPLE_NAME} ${EXAMPLE_ASSETS})
