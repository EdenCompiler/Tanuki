subsystem stories {
    dialogue watchkeeper-greeting {
        actor = watchkeeper;
        name = "Vela";
        text = "Please walk around the reeds. The young moths follow your footsteps.";
    }
    encounter reed-bank-defence {
        name = "Trouble at the reed bank";
        at = (55, 0, 31);
        radius = 7;
        wave = lantern-moth, 2;
        wave = paper-mantis, 1;
        coins = 8;
        xp = 5;
    }
}
