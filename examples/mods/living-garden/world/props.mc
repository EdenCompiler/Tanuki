subsystem world {
    object lantern {
        kind = lantern;
        at = (4,0,8);
        movable = false;
        mass = 5;
        radiance = 0;
    }
    region garden {
        name = "Living Garden";
        description = "The garden remembers the songs of its visitors.";
        center = (4,0,8);
        radius = 4;
    }
}
subsystem content {
    translation pt-br "Living Garden" = "Jardim Vivo";
    data ink_price = 1;
}
