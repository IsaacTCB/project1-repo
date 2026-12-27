engine_create_application(${EXAMPLE_NAME}
    src/sandbox_app.cpp
    src/scenes/main/main.cpp
    src/scenes/menu/menu.cpp
)

set(EXAMPLE_ASSETS
    assets/test.png
    assets/public_pixel.fnt
    assets/public_pixel.png
    assets/font.otf

    # license text, not game assets
    assets/font.license.txt
    assets/public_pixel.license.txt
)

# Adds engine-level warnings and compile definitions
engine_add_module(${EXAMPLE_NAME})

# Copy all assets after build
engine_add_assets(${EXAMPLE_NAME} ${EXAMPLE_ASSETS})
