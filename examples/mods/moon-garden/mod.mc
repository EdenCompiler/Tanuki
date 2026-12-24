// Native ModC 7 equivalent of the source SDK's opt-in beacon example.
mod moon-garden {
    api = 7;
    author = "Dev";
    license = "MIT";
    version = "1.0.0";
    description = "A glimmering moon garden beside the opening courtyard.";
    requires = "core";
    include "garden.mc";
    include "spells.mc";
    rig beacon {
        part foot { mesh = "cylinder"; surface = "stone"; scale = (.65,.22,.65); color = (.37,.42,.35); }
        part stem { mesh = "cylinder"; at = (0,.2,0); scale = (.12,1,.12); color = (.47,.34,.22); }
        part lantern { mesh = "sphere"; at = (0,1.25,0); scale = (.4,.48,.4); color = (.95,.72,.38); glow = .55; glow_swing = .2; frequency = 2; }
        part ring { mesh = "torus"; at = (0,1.2,0); scale = (.48,.10,.48); color = (.52,.34,.22); }
    }
    placement garden { rig = beacon; at = (-5.5,0,5.5); }
    translation pt-br "The Moon Garden" = "O Jardim Lunar";
    translation pt-br "My garden shares its light without asking a name." = "Meu jardim compartilha sua luz sem perguntar nomes.";
    data garden_name = "The Moon Garden";
    data light_cost = 1;
}
