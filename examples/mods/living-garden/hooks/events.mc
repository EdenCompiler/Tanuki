subsystem events {
    hook welcome {
        on = world-start;
        once = true;
        do flag("awakened", "", 1);
        do note("The Living Garden awakens.");
    }
    hook drum-lamp {
        on = drum;
        cooldown = 2;
        when flag.awakened == 1;
        do set("living-garden.lantern", "radiance", 1);
        do gain("mon", "", 3);
        do story("garden-song");
    }
    hook enter {
        on = region-enter;
        target = "living-garden.garden";
        once = true;
        do state-set("visited", "", 1);
        do note("The garden remembers you.");
    }
}
