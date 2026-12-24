mod reed-watch {
    api = 5;
    version = "1.0";
    author = "Dev";
    license = "MIT";
    description = "A waystation and a two-wave wildlife encounter.";
    requires = "core";
    include "world.mc"; // Subsystems can be split into small source files.
    include "stories.mc";
}
