// API8 sample; opt-in, no executable platform modules.
mod arcane-school {
    api = 8;
    author = "Dev"; license = "MIT"; version = "1.0";
    description = "Custom teacher, branching story, magical opponent, animated material and practice lesson.";
    subsystem world {
        creature teacher { species = tanuki; name = "Teacher"; at = (8,0,8); hostile = false; }
        creature rival { species = crane; name = "Paper Gale"; at = (18,0,18); hostile = true; }
    }
    subsystem stories {
        conversation greeting {
            title = "The Arcane School"; actor = teacher;
            page first {
                entry = true; speaker = "Teacher"; text = "Would you like to help the school?";
                choice yes { label = "Accept the invitation"; next = thanks; do flag("enrolled", "", 1); }
                choice no { label = "Not now"; next = end; }
            }
            page thanks { text = "Find our custom practice lesson in the Training Grove."; next = end; }
        }
    }
    subsystem combat {
        attack gust {
            near = 2; far = 14; windup = .9; strike = .5; recover = 1; track = .5; aim = player; radius = 3;
            release { burst(self,1.6,.4); }
            land { hit(mark,3,damage); burst(mark,3,.9); state_add(0,1); }
        }
        attack spark {
            near = 0; far = 25; windup = .25; strike = .1; recover = .4; aim = player;
            release { shot(mark,12,mul(damage,2),fire); state_add(0,-1); }
        }
        duelist bird {
            actor = rival; name = "Paper Gale"; hp = 17; speed = 4; radius = .7; keep = 5; damage = 1;
            taunt = "Watch my paper wings!"; defeat = "I yield.";
            move = gust; move = spark;
            decision { when = ge(reg(0),1); score = 10; move = spark; }
            decision { when = lt(reg(0),1); score = 10; move = gust; }
        }
    }
    subsystem training {
        lesson lamps {
            title = "The school's luminous exercise";
            description = "Learn a native Mandala operation with real practice lanterns.";
            prop lantern (-1,0); prop lantern (1,0);
            step light {
                text = "Cast a spell to light both lanterns."; keys = "Cast"; school = mandala; mode = play;
                recipe = "inscribe Light\nradiance of all-lanterns becomes 1";
                begin darken; begin refill; done event cast; done all-lit;
            }
        }
    }
    subsystem assets {
        material glazed {
            roughness = .25; metalness = .7; emission = .12;
            field base { op = fbm; period = 4; octaves = 3; seed = 7; }
            field ridges { op = ridged; a = base; }
            pigment = base; height = ridges; roughness-field = base;
            ramp(0,(.12,.25,.4)); ramp(1,(.75,.9,1));
            texture-size = 64; repeat = 2; normal-strength = .3;
            surface-shader = "surface { rgb=vec3(red*.8,green,blue); }";
            vertex-shader = "vertex { offset=vec3(0,.04*sin(time+x),0); }";
        }
        material light {
            blend = glow; alpha = .6;
            effect-shader = "effect { rgb=vec3(.2,.8,1); alpha=opacity; }";
        }
        rig beacon {
            part foot { mesh = "box"; material = glazed; scale = (.5,.65,.5); }
            part halo { mesh = "sphere"; material = light; at = (0,1.3,0); scale = (.3,.3,.3); bob = (0,.1,0); frequency = 2; }
        }
        placement school-beacon { rig = beacon; at = (10,0,8); }
    }
}
