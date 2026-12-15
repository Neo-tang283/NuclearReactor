#include <iostream>
#include <random>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <draw.h>
#include <string>
using namespace std;

#pragma comment(lib, "SDL3.lib")
#pragma comment(lib, "SDL3_ttf.lib")

// random seed initialize
std::random_device rd;
std::mt19937 gen(rd());
std::uniform_int_distribution<int> dist1000(1, 1000);
std::uniform_int_distribution<int> dist3600(1, 3600);
std::uniform_int_distribution<int> dist100000000(1, 100000000);


typedef struct color {
    int BGr, BGg, BGb;      // color for background
    int Nr, Ng, Nb;         // color for neutron
    int Ur, Ug, Ub;         // color for Uranium-235
    int Nonr, Nong, Nonb;   // color for non-fissile elements
    int Cr, Cg, Cb;         // color for carbon (control rods)
    int Xr, Xg, Xb;         // color for Xenon-135
    int Wcr, Wcg, Wcb;      // color for cold water
    int Whr, Whg, Whb;      // color for hot water
    int fr, fg, fb;         // color for fonts
    int wr, wg, wb;         // color for warning
} Color;

typedef struct neutron{
    float x, y, vx, vy;
    int type;
    struct neutron* prev;
    struct neutron* next;
} Neutron;
// x, y for location; vx, vy for velocity; type 0 for slow, 1 for fast; up, down to construct lists

typedef struct {
    float x, y;
    int type;
} Particles;
// x, y for location; type 1 for Uraniam-235, 2 for non-fissile elements, 3 for Xenon-135

typedef struct {
    int up, down, x, h, type;
} Ctrlrod;
// up, down, x for location; h for height; type 1 for control rods(absorb n), 2 for carbon rods(slow n)

typedef struct {
    float x, y, T;
} Water;
// x, y for location; T for temperature


bool collide(Neutron* neutron, Particles* atom, float distance) {
    if (abs(neutron -> x - atom -> x) <= distance && abs(neutron -> y - atom -> y) <= distance) {
        return true;
    }
    return false;
}

bool collideRod(Neutron* neutron, Ctrlrod* rod, float distance) {
    if (abs(neutron->x - rod->x) <= distance && neutron->y <= rod->down && neutron->y >= rod->up) {
        return true;
    }
    return false;
}

bool movement(Neutron* neutron, int width, int height, int Rp) {
    neutron->x += neutron->vx;
    neutron->y += neutron->vy;

    if (neutron->x > width || neutron->x < 0 || neutron->y > height || neutron->y < 0) {
        return true;
    }
    return false;
}

Neutron* germ(Neutron* neutron, int x, int y, int v_slow, int v_fast, int type, float theta, float vx = 0, float vy = 0) {
    Neutron* n = (Neutron*)malloc(sizeof(Neutron));
    if (!n || !neutron) {
        return nullptr;
    }

    n->x = x;
    n->y = y;
    if (vx == 0 && vy == 0) {
        n->vx = (v_slow * (type - 1) * (-1) + v_fast * (type)) * cos(theta);
        n->vy = (v_slow * (type - 1) * (-1) + v_fast * (type)) * sin(theta);
    }
    else {
        n->vx = vx;
        n->vy = vy;
    }
    n->type = type;

    if (neutron->next) {
        neutron->next->prev = n;
    }
    n->next = neutron->next;
    n->prev = neutron;
    neutron->next = n;
    return n;
}
Neutron* destroy(Neutron* n) {
    if (!n) return NULL;

    Neutron* prev = n->prev;

    if (n->prev) {
        n->prev->next = n->next;
    }
    if (n->next) {
        n->next->prev = n->prev;
    }

    free(n);
    return prev ? prev : (n->next ? n->next : NULL);
}

Neutron* react(Neutron* neutron, Particles* atom, int v_slow, int v_fast, int XenonRate) {
    if (atom->type == 2) {
        return neutron;    // no reaction happens
    }

    if (atom->type == 1) {
        // confirm if 2 or 3 or 4 netrons are produced
        int i = dist1000(gen);
        if (i <= 540) {
            i = 2;
        }
        else if (i <= 950) {
            i = 3;
        }
        else {
            i = 4;
        }

        float theta;
        for (; i > 1; i--) {
            theta = ((float)dist3600(gen)) / 180 * 3.1415926;
            germ(neutron, neutron->x, neutron->y, v_slow, v_fast, 1, theta);
        }
        theta = (theta + (float)dist3600(gen)) / 180 * 3.1415926;
        neutron->type = 1;
        neutron->vx = v_fast * cos(theta);
        neutron->vy = v_fast * sin(theta);

        if (dist1000(gen) <= XenonRate) {
            atom->type = 3;
        }
        else {
            atom->type = 2;
        }
    }
    else if (atom->type == 3) {
        atom->type = 2;
        neutron = destroy(neutron);
    }

    return neutron;        // reaction happens
}



int main(int argc, char* argv[]) {
    // SDL initialize
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL could not initialize! SDL_Error: |%s|\n", SDL_GetError());
        return 1;
    }


    // variable define

    // get resolutiion of screen
    SDL_DisplayID displayID = SDL_GetPrimaryDisplay();
    const SDL_DisplayMode* display_mode = SDL_GetDesktopDisplayMode(displayID);
    int width, height;
    if (!display_mode) {
        printf("Failed to get desktop display mode! SDL_Error: %s\n", SDL_GetError());
        width = 1920;
        height = 1080;
    }
    else {
        width = display_mode->w;
        height = display_mode->h;
    }

    int colortype = 1;                      // color 1 for bright, 2 for dark

    const int qttx = 32, qtty = 18;         // quantity of particles on x,y axis

    int reactwid = width * 0.9;                     // width of reactor
    int Rp = reactwid / qttx / 4, Rn = Rp / 2;      // radius of particles and neutron
    int reacthgt = (qtty) * Rp * 3.8;               // height of reactor
    int marginx = (width - reactwid) / 5, marginup = (height - reacthgt) / 1.5; // margin on x and y

    float v_slow = (float)width / 640;              // slow neutron velocity
    float v_fast = (float)width / 384;              // fast neutron velocity
    int Uranium_enrich = 150;                       // Uranium enrichment ( 1/1000 )
    float Rod_Proportion = 4.5 / 7;                 // proportion of carbon rod on control rod
    int Xenon_Rate = 59;                            // rate to decay into Xenon after react
    int Replace_Rate = 1 + Uranium_enrich / 200;    // fuel replacement rate ( 1/1000 , per sec )
    int Neutron_Emission = 50000;                   // rate of radiactive decay and emit neutron ( 1/1e8 )
    int Water_Absorb = 500000;                      // rate that neutron absorbed by water ( 1/1e8 )
    int Water_HeatSpeed = 3;                        // speed of a neutron heating water
    int Water_ColdSpeed = 1;                        // speed of colding water
    int Target_Nqtt = 40;                           // target neutron number ( might change )


    
    // SDL and window and font initialize

    SDL_Window* window = SDL_CreateWindow("Nuclear Reactor", width, height, SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::cerr << "SDL_CreateWindow Error: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    TTF_Init();
    TTF_Font* font = TTF_OpenFont("xwzk.ttf", (int)width / 53.33333);
    TTF_Font* font_menu = TTF_OpenFont("xwzk.ttf", (int)width / 30.47619);
    TTF_Font* font_Title = TTF_OpenFont("xwzk.ttf", (int)width / 17.77777);
    if (!font || !font_menu || !font_Title) {
        std::cerr << "Failed to load font: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    // initialize color
    Color c;
    if (colortype == 1) {
        c.BGr = 255;    c.BGg = 255;    c.BGb = 255;
        c.Nr = 0;       c.Ng = 0;       c.Nb = 0;
        c.Ur = 50;      c.Ug = 100;     c.Ub = 255;
        c.Nonr = 200;   c.Nong = 200;   c.Nonb = 200;
        c.Cr = 10;      c.Cg = 10;      c.Cb = 10;
        c.Xr = 50;      c.Xg = 50;      c.Xb = 50;
        c.Wcr = 220;    c.Wcg = 240;    c.Wcb = 255;
        c.Whr = 255;    c.Whg = 170;    c.Whb = 170;
        c.fr = 0;       c.fg = 0;       c.fb = 0;
        c.wr = 255;     c.wg = 50;      c.wb = 50;
    }




    // initialize neutron
    int Nqtt[10] = {};   // quantity of neutron
    for (int i = 0; i < qttx / 8; i++) {
        Nqtt[i] = 0;
    }
    Nqtt[8] = Nqtt[0] + Nqtt[1] + Nqtt[2] + Nqtt[3] + Nqtt[4] + Nqtt[5] + Nqtt[6] + Nqtt[7];

    Neutron* head = (Neutron*)malloc(sizeof(Neutron));
    head->next = (Neutron*)malloc(sizeof(Neutron));

    head->prev = NULL;
    head->x = 0;
    head->y = 0;
    head->vx = 0;
    head->vy = 0;
    head->type = -1;

    head->next->x = 0;
    head->next->y = 0;
    head->next->vx = 0;
    head->next->vy = 0;
    head->next->prev = head;
    head->next->next = NULL;
    head->next->type = -1;

    for (int i = 0; i < 20; i++) {
        germ(head, marginx + reactwid / 20 * i, marginup + reacthgt / 2, v_slow, v_fast, 0, (float)dist3600(gen) / 180 * 3.1415926);
    }

    // initialize particles and water
    int Uqtt[2] = {qttx * qtty, 0};     // quantity of Uranium
    int evaporate = 0;                  // quantity of evaporated water
    Particles pcs[qtty][qttx];
    Water water[qtty][qttx];

    for (int i = 0; i < qtty; i++) {
        for (int j = 0; j < qttx; j++) {
            pcs[i][j].x = marginx + (j + 1) * Rp * 3.8;
            pcs[i][j].y = marginup + (i + 0.5) * Rp * 3.8;
            water[i][j].x = marginx + (j + 1) * Rp * 3.8;
            water[i][j].y = marginup + (i + 0.5) * Rp * 3.8;
            if (dist1000(gen) <= Uranium_enrich){
                pcs[i][j].type = 1;
            }
            else {
                pcs[i][j].type = 2;
            }
            water[i][j].T = 20;
        }
    }

    // initialize control rods
    const int RodNum = qttx / 2 + 1;
    const int RodTotal = qttx / 2 + 1 + qttx / 4;
    string lift = "\0";
    Ctrlrod rod[RodTotal];       // Carbon control rods
    for (int i[2] = { 0, qttx / 2 + 1 }; i[0] < RodNum; i[0]++) {
        rod[i[0]].x = marginx + (2 * i[0] + 0.5) * Rp * 3.8;
        rod[i[0]].h = reacthgt;
        rod[i[0]].type = 2 - i[0] % 2;
        if (rod[i[0]].type == 2) {
            rod[i[0]].up = marginup;
            rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
        }
        else if (rod[i[0]].type == 1) {
            rod[i[0]].up = (height - reacthgt) / 3 - rod[i[0]].h / 2;
            rod[i[0]].down = (height - reacthgt) / 3 + rod[i[0]].h / 2;
            if (i[1] < RodTotal) {
                rod[i[1]].type = 2;
                rod[i[1]].x = rod[i[0]].x;
                rod[i[1]].h = Rod_Proportion * reacthgt;
                rod[i[1]].up = rod[i[0]].down;
                rod[i[1]].down = rod[i[1]].up + rod[i[1]].h;
                i[1]++;
            }
        }
    }


    // initialize game loop
    bool running = true;
    bool game = true;
    bool menu = true;
    bool pause = true;
    bool autorod = true;
    bool stop = true;
    int submenu = 0;
    bool settings = false;
    bool restart = false;
    int help = 0;
    int accident = 0;
    bool slown = false;
    bool fastn = false;
    bool coldw = false;
    bool hotw = false;
    bool vapor = false;
    bool ctlrod = false;
    bool modrator = false;
    bool Uran = false;
    bool nonfis = false;
    bool Xen = false;
    bool info = false;
    bool accinfo = false;
    bool reset = false;
    int resize = 0;
    int stage = 0;
    bool explode = false;

    SDL_Event input;
    int times = 0;      // loop times
    SDL_Event dummy;
    while (SDL_PollEvent(&dummy)) {}    // clear all event

    // starting interface
    SDL_SetRenderDrawColor(renderer, c.BGr, c.BGg, c.BGb, 255);
    SDL_RenderClear(renderer);

    SDL_Color title_color = { c.fr,c.fg,c.fb,255 };
    DrawText(renderer, "RBMK-1000", font_Title, width * 3 / 8, height * 3 / 8, title_color);
    DrawText(renderer, "Nuclear Reactor", font_Title, width * 4 / 8, height * 4 / 8, title_color);
    DrawText(renderer, "切尔诺贝利反应堆模拟", font_menu, width * 6 / 8, height * 5 / 8, title_color);
    DrawText(renderer, "Press any button", font, width * 0.5, height * 7 / 9, title_color);
    SDL_Color footprint_color = { c.fr,c.fg,c.fb,100 };
    DrawText(renderer, "made by neo", font, width * 8 / 9, height * 9 / 10, footprint_color);

    SDL_RenderPresent(renderer);

    while (true) {
        SDL_WaitEvent(&input);
        if (input.type == SDL_EVENT_QUIT) {
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 0;
        }
        if (input.type == SDL_EVENT_KEY_DOWN || input.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            break;
        }
    }
    SDL_RenderClear(renderer);
    DrawText(renderer, "This is a simple 2D demo to illustrate the RBMK-1000 nuclear reactor", font, width / 2, height / 2, title_color);
    SDL_RenderPresent(renderer);
    SDL_Delay(3000);

    running = true;
    game = true;
    menu = false;
    pause = false;
    autorod = true;
    stop = false;
    submenu = false;
    settings = false;
    restart = false;
    accident = 0;
    stage = 0;
    explode = false;

    int Uenrich = Uranium_enrich;
    float RodProportion = Rod_Proportion;
    int XenonRate = Xenon_Rate;
    int ReplaceRate = Replace_Rate;
    int NeutronEmission = Neutron_Emission;
    int WaterAbsorb = Water_Absorb;
    int WaterHeatSpeed = Water_HeatSpeed;
    int WaterColdSpeed = Water_ColdSpeed;
    int TargetNqtt = Target_Nqtt;
    float vartemp[9] = { Uenrich,RodProportion,XenonRate,ReplaceRate,NeutronEmission,WaterAbsorb,WaterHeatSpeed,WaterColdSpeed,TargetNqtt };

    // game loop
    while (running) {
        if (resize) {
            switch (resize) {
            case 1:
                width = 1280;   height = 720;
                break;
            case 2:
                width = 1600;   height = 900;
                break;
            case 3:
                width = 1920;   height = 1080;
                break;
            case 4:
                width = 2560;   height = 1440;
                break;
            case 5:
                width = 2880;   height = 1800;
                break;
            case 6:
                width = 3840;   height = 2160;
                break;
            case 7: // full screen
                width = display_mode->w;
                height = display_mode->h;
                break;
            default:
                break;
            }
            reactwid = width * 0.9;
            Rp = reactwid / qttx / 4, Rn = Rp / 2;
            reacthgt = (qtty)*Rp * 3.8;
            marginx = (width - reactwid) / 5, marginup = (height - reacthgt) / 1.5;
            v_slow = (float)width / 640;
            v_fast = (float)width / 384;
            restart = true;
            font = TTF_OpenFont("xwzk.ttf", (int)width / 53.33333);
            font_menu = TTF_OpenFont("xwzk.ttf", (int)width / 30.47619);
            font_Title = TTF_OpenFont("xwzk.ttf", (int)width / 17.77777);
            if (!font || !font_menu || !font_Title) {
                std::cerr << "Failed to load font: " << SDL_GetError() << std::endl;
                SDL_Quit();
                return 1;
            }
            SDL_SetWindowFullscreen(window, 0);
            SDL_SetWindowBordered(window, true);
            SDL_SetWindowSize(window, width, height);
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            resize = 0;
        }

        if (reset) {
            // reset variable
            Uenrich = Uranium_enrich;
            RodProportion = Rod_Proportion;
            XenonRate = Xenon_Rate;
            ReplaceRate = Replace_Rate;
            NeutronEmission = Neutron_Emission;
            WaterAbsorb = Water_Absorb;
            WaterHeatSpeed = Water_HeatSpeed;
            WaterColdSpeed = Water_ColdSpeed;
            TargetNqtt = Target_Nqtt;
            vartemp[0] = Uenrich;
            vartemp[1] = RodProportion;
            vartemp[2] = XenonRate;
            vartemp[3] = ReplaceRate;
            vartemp[4] = NeutronEmission;
            vartemp[5] = WaterAbsorb;
            vartemp[6] = WaterHeatSpeed;
            vartemp[7] = WaterColdSpeed;
            vartemp[8] = TargetNqtt;
            accident = 0;
            stage = 0;
            reset = false;
        }

        if (accident == -1) {
            // return variable
            Uenrich = vartemp[0];
            RodProportion = vartemp[1];
            XenonRate = vartemp[2];
            ReplaceRate = vartemp[3];
            NeutronEmission = vartemp[4];
            WaterAbsorb = vartemp[5];
            WaterHeatSpeed = vartemp[6];
            WaterColdSpeed = vartemp[7];
            TargetNqtt = vartemp[8];
            accident = 0;
            stage = 0;
        }
        else if(accident == 1){
            // the variable when accident happens
            vartemp[0] = Uenrich;
            vartemp[1] = RodProportion;
            vartemp[2] = XenonRate;
            vartemp[3] = ReplaceRate;
            vartemp[4] = NeutronEmission;
            vartemp[5] = WaterAbsorb;
            vartemp[6] = WaterHeatSpeed;
            vartemp[7] = WaterColdSpeed;
            vartemp[8] = TargetNqtt;
            stage = 1;
            times = 0;
            accident = 2;
        }

        float averageroddown = 0;
        for (int i = 1; i < 16; i += 2) {
            averageroddown += rod[i].down;
        }
        switch (stage) {
        case 1: // power drop to 20%
            Uenrich = 100;
            RodProportion = Rod_Proportion;
            XenonRate = 400;
            ReplaceRate = 2;
            NeutronEmission = 50000;
            WaterAbsorb = 1000000;
            WaterHeatSpeed = 3;
            WaterColdSpeed = 1.5;
            TargetNqtt = 20;
            if (Nqtt[9] < 20 && times >= 800) {
                stage++;
                times = 0;
            }
            break;
        case 2: // power drop to 1%
            Uenrich = 100;
            RodProportion = Rod_Proportion;
            XenonRate = 990;
            ReplaceRate = 1;
            NeutronEmission = 20000;
            WaterAbsorb = 1000000;
            WaterHeatSpeed = 3;
            WaterColdSpeed = 1.5;
            TargetNqtt = 30;
            if (Nqtt[9] < 7 && times >= 500) {
                stage++;
                times = 0;
            }
            break;
        case 3: // try to increase power
            Uenrich = 150;
            RodProportion = Rod_Proportion;
            XenonRate = 800;
            ReplaceRate = 1;
            NeutronEmission = 20000;
            WaterAbsorb = 800000;
            WaterHeatSpeed = 3;
            WaterColdSpeed = 1.5;
            TargetNqtt = 30;
            if (Nqtt[9] > 15 && times >= 500) {
                stage++;
                times = 0;
            }
            break;
        case 4: // test starts
            autorod = false;
            for (int i = 1; i < 16; i += 2) {
                if (rod[i].down >= marginup - 0.7 * RodProportion * rod[i].h) {
                    autorod = true;
                    break;
                }
            }
            Uenrich = 170;
            RodProportion = Rod_Proportion;
            XenonRate = 59;
            ReplaceRate = 3;
            NeutronEmission = 10000;
            WaterAbsorb = 500000;
            WaterHeatSpeed = 3;
            WaterColdSpeed = 0.5;
            TargetNqtt = 1000; 
            if (Nqtt[9] > 70) {
                stage++;
                times = 0;
            }
            break;
        case 5: // accident begins
            averageroddown = averageroddown / 8;
            stop = false;
            if (averageroddown <= marginup + 0.15 * reacthgt) {
                stop = true;
            }
            autorod = false;
            Uenrich = 200;
            RodProportion = Rod_Proportion;
            XenonRate = 59;
            ReplaceRate = 10;
            NeutronEmission = 50000;
            WaterAbsorb = 500000;
            WaterHeatSpeed = 3;
            WaterColdSpeed = 0.5;
            TargetNqtt = 20;
            break;
        default:
            break;
        }

        if (restart) {
            // restart game
            restart = false;
            accident = false;
            stage = 0;

            // free malloc
            Neutron* fr = head;
            while (fr != NULL) {
                Neutron* temp = fr->next;
                free(fr);
                fr = temp;
            }

            head = (Neutron*)malloc(sizeof(Neutron));
            head->next = (Neutron*)malloc(sizeof(Neutron));

            head->prev = NULL;
            head->x = 0;
            head->y = 0;
            head->vx = 0;
            head->vy = 0;
            head->type = -1;

            head->next->x = 0;
            head->next->y = 0;
            head->next->vx = 0;
            head->next->vy = 0;
            head->next->prev = head;
            head->next->next = NULL;
            head->next->type = -1;

            for (int i = 0; i < 20; i++) {
                germ(head, marginx + reactwid / 20 * i, marginup + reacthgt / 2, v_slow, v_fast, 0, (float)dist3600(gen) / 180 * 3.1415926);
            }

            // initialize particles and water
            evaporate = 0;                  // quantity of evaporated water
            for (int i = 0; i < qtty; i++) {
                for (int j = 0; j < qttx; j++) {
                    pcs[i][j].x = marginx + (j + 1) * Rp * 3.8;
                    pcs[i][j].y = marginup + (i + 0.5) * Rp * 3.8;
                    water[i][j].x = marginx + (j + 1) * Rp * 3.8;
                    water[i][j].y = marginup + (i + 0.5) * Rp * 3.8;
                    if (dist1000(gen) <= Uenrich) {
                        pcs[i][j].type = 1;
                    }
                    else {
                        pcs[i][j].type = 2;
                    }
                    water[i][j].T = 20;
                }
            }

            // initialize control rods
            string lift = "\0";
            for (int i[2] = { 0, qttx / 2 + 1 }; i[0] < RodNum; i[0]++) {
                rod[i[0]].x = marginx + (2 * i[0] + 0.5) * Rp * 3.8;
                rod[i[0]].h = reacthgt;
                rod[i[0]].type = 2 - i[0] % 2;
                if (rod[i[0]].type == 2) {
                    rod[i[0]].up = marginup;
                    rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                }
                else if (rod[i[0]].type == 1) {
                    rod[i[0]].up = (height - reacthgt) / 3 - rod[i[0]].h / 2;
                    rod[i[0]].down = (height - reacthgt) / 3 + rod[i[0]].h / 2;
                    if (i[1] < RodTotal) {
                        rod[i[1]].type = 2;
                        rod[i[1]].x = rod[i[0]].x;
                        rod[i[1]].h = Rod_Proportion * reacthgt;
                        rod[i[1]].up = rod[i[0]].down;
                        rod[i[1]].down = rod[i[1]].up + rod[i[1]].h;
                        i[1]++;
                    }
                }
            }
        }

        // main game loop
        if (!pause && !menu) {
            SDL_SetRenderDrawColor(renderer, c.BGr, c.BGg, c.BGb, 255);     // set background
            SDL_RenderClear(renderer);                                      // clear


            evaporate = 0;
            int rplcrate = ReplaceRate;
            int nemit = NeutronEmission;
            Uqtt[1] = 0;

            if (stop) {
                // Emergency stop
                nemit = 5000;
                lift = "\0";
                for (int i[2] = { 1,qttx / 2 + 1 }; i[0] < RodNum; i[0] += 2) {
                    if (rod[i[0]].up < marginup) {
                        rod[i[0]].up += v_fast;
                    }
                    else {
                        rod[i[0]].up = marginup;
                    }
                    rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                    if (i[1] < RodTotal) {
                        rod[i[1]].up = rod[i[0]].down;
                        rod[i[1]].down = rod[i[1]].up + rod[i[1]].h;
                        i[1]++;
                    }
                }
            }


            for (int i = 0; i < qtty; i++) {
                for (int j = 0; j < qttx; j++) {
                    // water
                    SDL_FRect rect = { water[i][j].x - 1.7 * Rp, water[i][j].y - 1.7 * Rp, 3.4 * Rp, 3.4 * Rp };
                    if (water[i][j].T < 20) {
                        water[i][j].T = 20;
                    }
                    if (water[i][j].T <= 100) {
                        int r = c.Wcr * (1.25 - water[i][j].T / 80) + c.Whr * (water[i][j].T / 80 - 0.25);
                        int g = c.Wcg * (1.25 - water[i][j].T / 80) + c.Whg * (water[i][j].T / 80 - 0.25);
                        int b = c.Wcb * (1.25 - water[i][j].T / 80) + c.Whb * (water[i][j].T / 80 - 0.25);
                        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
                    }
                    else {
                        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 0);
                    }
                    SDL_RenderFillRect(renderer, &rect);
                    water[i][j].T -= WaterColdSpeed;

                    // particles
                    switch (pcs[i][j].type) {
                    case 1: // Uranium-235
                        SDL_SetRenderDrawColor(renderer, c.Ur, c.Ug, c.Ub, 255);
                        Uqtt[1]++;
                        break;
                    case 2: // non-fissile elements
                        SDL_SetRenderDrawColor(renderer, c.Nonr, c.Nong, c.Nonb, 255);
                        break;
                    case 3: // Xenon-135
                        SDL_SetRenderDrawColor(renderer, c.Xr, c.Xg, c.Xb, 255);
                    default:
                        break;
                    }
                    if (pcs[i][j].type == 2 && dist100000000(gen) <= nemit) {
                        germ(head, pcs[i][j].x, pcs[i][j].y, v_slow, v_fast, 0, (float)dist3600(gen) / 180 * 3.1415926);
                    }
                    else if (pcs[i][j].type == 2 && dist1000(gen) <= rplcrate && Uqtt[0] < qttx * qtty * Uenrich / 1000) {
                        pcs[i][j].type = 1;
                    }

                    FillCircle(renderer, pcs[i][j].x, pcs[i][j].y, Rp);
                }
            }
            Uqtt[0] = Uqtt[1];


            // control rod movement
            if (autorod) {
                for (int i[2] = { 1,qttx / 2 + 1 }; i[0] < RodNum; i[0] += 2) {
                    // to absorb neutron
                    int vlift = 0.5 * (v_slow + v_fast);
                    if (Nqtt[i[0] / 2] < TargetNqtt / 7 && rod[i[0]].down >= marginup - 0.7 * RodProportion * rod[i[0]].h) {
                        rod[i[0]].up -= 0.5 * vlift;
                        rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                    }
                    if (Nqtt[i[0] / 2] > TargetNqtt / 7 && rod[i[0]].up < marginup) {
                        rod[i[0]].up += 0.5 * vlift;
                        rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                    }
                    if (Nqtt[8] < TargetNqtt && rod[i[0]].down >= marginup - 0.7 * RodProportion * rod[i[0]].h) {
                        rod[i[0]].up -= vlift;
                        rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                        lift = "↑";
                    }
                    if (Nqtt[8] > TargetNqtt && rod[i[0]].up < marginup) {
                        rod[i[0]].up += vlift;
                        rod[i[0]].down = rod[i[0]].up + rod[i[0]].h;
                        lift = "↓";
                    }
                    if (i[1] < RodTotal) {
                        rod[i[1]].up = rod[i[0]].down;
                        rod[i[1]].down = rod[i[1]].up + rod[i[1]].h;
                        i[1]++;
                    }
                }
            }
            else {
                lift = "\0";
            }
            // control rod draw
            for (int i = 0; i < RodTotal; i++) {
                SDL_FRect rect = { rod[i].x - Rn, rod[i].up, Rn * 2, rod[i].h };
                SDL_SetRenderDrawColor(renderer, c.Cr, c.Cg, c.Cb, 255);
                switch (rod[i].type) {
                case 1:     // to absorb neutron
                    DrawRectWidth(renderer, &rect, Rn / 2);
                    break;
                case 2:     // to slow neutron
                    SDL_RenderFillRect(renderer, &rect);
                    break;
                default:
                    break;
                }
            }


            Neutron* n = head->next;
            SDL_SetRenderDrawColor(renderer, c.Nr, c.Ng, c.Nb, 255);
            for (int i = 0; i < 8; i++) {
                Nqtt[i] = 0;
            }

            while (n != nullptr && n->type != -1) {
                Neutron* current = n;
                n = n->next;

                // neutron movement and collide with particles
                if (movement(current, width, height, Rp)) {
                    destroy(current);
                    continue;
                }
                for (int i = 0; i < qtty; i++) {
                    for (int j = 0; j < qttx; j++) {
                        if (collide(current, &pcs[i][j], Rp)) {
                            if (current->type == 0) {
                                current = react(current, &pcs[i][j], v_slow, v_fast, XenonRate);
                            }
                        }
                    }
                }
                // neutron collide with control rod
                for (int i = 0; i < RodTotal; i++) {
                    if (collideRod(current, &rod[i], Rn)) {
                        if (rod[i].type == 1) {
                            destroy(current);
                            continue;
                        }
                        if (current->type == 1 && rod[i].type == 2) {
                            germ(current, current->x, current->y, v_slow, v_fast, 0, 0, 0 - current->vx, current->vy);
                            destroy(current);
                            continue;
                        }
                    }
                }
                // count neutron number by catorgizing into array
                int temp = 8 * (current->x - rod[0].x) / (rod[RodNum - 1].x - rod[0].x);
                if (temp >= 0 && temp <= 7) {
                    Nqtt[temp]++;
                }

                // boiling water it passes and compare if absorbed by water
                int tmpi = qtty * (current->y - (marginup + 0.5 * Rp * 3.8)) / ((marginup + (qtty + 0.5) * Rp * 3.8) - (marginup + 0.5 * Rp * 3.8));
                int tmpj = qttx * (current->x - (marginx + Rp * 3.8)) / ((marginx + (qttx + 1) * Rp * 3.8) - (marginx + Rp * 3.8));
                if (tmpi < qtty && tmpi >= 0 && tmpj < qttx && tmpj >= 0) {
                    water[tmpi][tmpj].T += WaterHeatSpeed;
                }

                if (current->type == 0 && water[tmpi][tmpj].T < 100 && dist100000000(gen) <= WaterAbsorb) {
                    destroy(current);
                    continue;
                }

                switch (current->type) {
                case 0:
                    FillCircle(renderer, current->x, current->y, Rn);
                    break;
                case 1:
                    DrawCircleWidth(renderer, current->x, current->y, Rn, Rn / 2);
                    break;
                default:
                    break;
                }
            }

            Nqtt[8] = Nqtt[0] + Nqtt[1] + Nqtt[2] + Nqtt[3] + Nqtt[4] + Nqtt[5] + Nqtt[6] + Nqtt[7];
        }
        else {
            pause = true;

            SDL_SetRenderDrawColor(renderer, c.BGr, c.BGg, c.BGb, 255);     // set background black
            SDL_RenderClear(renderer);                                      // clear

            for (int i = 0; i < qtty; i++) {
                for (int j = 0; j < qttx; j++) {
                    // water
                    SDL_FRect rect = { water[i][j].x - 1.7 * Rp, water[i][j].y - 1.7 * Rp, 3.4 * Rp, 3.4 * Rp };
                    if (water[i][j].T < 20) {
                        water[i][j].T = 20;
                    }
                    if (water[i][j].T <= 100) {
                        int r = c.Wcr * (1.25 - water[i][j].T / 80) + c.Whr * (water[i][j].T / 80 - 0.25);
                        int g = c.Wcg * (1.25 - water[i][j].T / 80) + c.Whg * (water[i][j].T / 80 - 0.25);
                        int b = c.Wcb * (1.25 - water[i][j].T / 80) + c.Whb * (water[i][j].T / 80 - 0.25);
                        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
                    }
                    else {
                        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 0);
                    }
                    SDL_RenderFillRect(renderer, &rect);

                    // particles
                    switch (pcs[i][j].type) {
                    case 1: // Uranium-235
                        SDL_SetRenderDrawColor(renderer, c.Ur, c.Ug, c.Ub, 255);
                        break;
                    case 2: // non-fissile elements
                        SDL_SetRenderDrawColor(renderer, c.Nonr, c.Nong, c.Nonb, 255);
                        break;
                    case 3: // Xenon-135
                        SDL_SetRenderDrawColor(renderer, c.Xr, c.Xg, c.Xb, 255);
                    default:
                        break;
                    }

                    FillCircle(renderer, pcs[i][j].x, pcs[i][j].y, Rp);
                }
            }

            // control rod draw
            for (int i = 0; i < RodTotal; i++) {
                SDL_FRect rect = { rod[i].x - Rn, rod[i].up, Rn * 2, rod[i].h };
                SDL_SetRenderDrawColor(renderer, c.Cr, c.Cg, c.Cb, 255);
                switch (rod[i].type) {
                case 1:     // to absorb neutron
                    DrawRectWidth(renderer, &rect, Rn / 2);
                    break;
                case 2:     // to slow neutron
                    SDL_RenderFillRect(renderer, &rect);
                    break;
                default:
                    break;
                }
            }


            Neutron* n = head->next;
            SDL_SetRenderDrawColor(renderer, c.Nr, c.Ng, c.Nb, 255);
            while (n->next != NULL) {
                switch (n->type) {
                case 0:
                    FillCircle(renderer, n->x, n->y, Rn);
                    break;
                case 1:
                    DrawCircleWidth(renderer, n->x, n->y, Rn, Rn / 2);
                    break;
                default:
                    break;
                }
                n = n->next;
            }
        }

        // reactor explode
        if (Nqtt[8] > 800 && game) {
            explode = true;
            pause = true;
            submenu = 1;
            menu = false;
            game = false;
        }
        
        // display neutron quantity
        if (times % 20 == 0) {
            Nqtt[9] = Nqtt[8];
        }
        string Nqtt_string = to_string(Nqtt[9]) + lift;
        SDL_Color fontcolor = { c.fr,c.fg,c.fb,255 };
        DrawText(renderer, Nqtt_string, font_menu, marginx + 62.7 * Rp, marginup * 2 / 3, fontcolor);
        
        if (!autorod) {
            DrawButton(renderer, "not auto", font, marginx + 17.1 * Rp, marginup * 2 / 3, c.wr, c.wg, c.wb, 255, 1);
        }
        if (pause) {
            DrawButton(renderer, "pause", font, marginx + 108.3 * Rp, marginup * 2 / 3, c.wr, c.wg, c.wb, 255, 1);
        }


        // game menu, ui and quit

        SDL_FRect menubutton = DrawButton(renderer, "MENU", font_menu, width - 3 * marginx, height / 4, c.fr, c.fg, c.fb, 255, game);
        string pausebut = "     ";
        if (pause) {
            pausebut = "Resum";
        }
        else{
            pausebut = "Pause";
        }
        SDL_FRect pausebutton = DrawButton(renderer, pausebut, font_menu, width - 3 * marginx, height * 4 / 8, c.fr, c.fg, c.fb, 255, game);
        SDL_FRect autobutton = DrawButton(renderer, " Auto ", font_menu, width - 3 * marginx, height * 5 / 8, c.fr, c.fg, c.fb, 255, game);
        SDL_FRect stopbutton = DrawButton(renderer, "STOP", font_menu, width - 3 * marginx, height * 6 / 8, c.wr, c.wg, c.wb, 255, game);
        switch (stage) {
        case 1:
            DrawText(renderer, "stage 1", font_menu, width - 3 * marginx, marginup * 2 / 3, fontcolor);
            break;
        case 2:
            DrawText(renderer, "stage 2", font_menu, width - 3 * marginx, marginup * 2 / 3, fontcolor);
            break;
        case 3:
            DrawText(renderer, "stage 3", font_menu, width - 3 * marginx, marginup * 2 / 3, fontcolor);
            break;
        case 4:
            DrawText(renderer, "stage 4", font_menu, width - 3 * marginx, marginup * 2 / 3, fontcolor);
            break;
        case 5:
            DrawText(renderer, "stage 5", font_menu, width - 3 * marginx, marginup * 2 / 3, fontcolor);
            break;
        default:
            break;
        }

        if (menu) {
            SDL_FRect menu_background_rect = { -5, -5, width + 10, height + 10 };
            SDL_SetRenderDrawColor(renderer, c.BGr, c.BGg, c.BGb, 220);
            SDL_RenderFillRect(renderer, &menu_background_rect);
            DrawText(renderer, "RBMK-1000 Nuclear Reactor", font_menu, width / 2, height * 2 / 8, fontcolor);
            DrawText(renderer, "M e n u", font_Title, width / 2, height * 3 / 8, fontcolor);
        }
        SDL_FRect backbutton = DrawButton(renderer, "Back", font_Title, width * 1 / 4, height * 7 / 9, c.fr, c.fg, c.fb, 255, menu);
        SDL_FRect settingsbutton = DrawButton(renderer, "Settings", font_Title, width * 2 / 4, height * 7 / 9, c.fr, c.fg, c.fb, 255, menu);
        SDL_FRect quitbutton = DrawButton(renderer, "Quit", font_Title, width * 3 / 4, height * 7 / 9, c.fr, c.fg, c.fb, 255, menu);
        SDL_FRect rerstartbutton = DrawButton(renderer, "restart", font_menu, width * 1 / 4, height * 5 / 9, c.fr, c.fg, c.fb, 255, menu);
        SDL_FRect helpbutton = DrawButton(renderer, "help", font_menu, width * 2 / 4, height * 5 / 9, c.fr, c.fg, c.fb, 255, menu);
        string accidentbut = "           ";
        if (accident == 0) {
            accidentbut = "start accident";
        }
        if (accident == 2) {
            accidentbut = "stop accident";
        }
        SDL_FRect accidentbutton = DrawButton(renderer, accidentbut, font_menu, width * 3 / 4, height * 5 / 9, c.fr, c.fg, c.fb, 255, menu);
        if (submenu) {
            SDL_FRect menu_background_rect = { -5, -5, width + 10, height + 10 };
            SDL_SetRenderDrawColor(renderer, c.BGr, c.BGg, c.BGb, 250);
            SDL_RenderFillRect(renderer, &menu_background_rect);
        }
        SDL_FRect Xbutton = DrawButton(renderer, " X ", font_menu, width * 0.95, height * 0.1, c.fr, c.fg, c.fb, 255, submenu);

        if (help == 1) {
            SDL_SetRenderDrawColor(renderer, c.Nr, c.Ng, c.Nb, 255);
            FillCircle(renderer, 1.5 / 16 * width, 1.5 / 7 * height, Rp);                       // slow neutron
            DrawCircleWidth(renderer, 1.5 / 16 * width, 2.5 / 7 * height, Rp, Rp / 2);          // fast neutron
            SDL_FRect coldwater = { 1.5 / 16 * width - 2 * Rp, 3.5 / 7 * height - 2 * Rp, 4 * Rp, 4 * Rp };
            SDL_SetRenderDrawColor(renderer, 0.5 * c.Wcr, 0.8 * c.Wcg, c.Wcb, 255);
            SDL_RenderFillRect(renderer, &coldwater);                                           // cold water
            SDL_FRect hotwater = { 1.5 / 16 * width - 2 * Rp, 4.5 / 7 * height - 2 * Rp, 4 * Rp, 4 * Rp };
            SDL_SetRenderDrawColor(renderer, c.Whr, c.Whg, c.Whb, 255);
            SDL_RenderFillRect(renderer, &hotwater);                                            // hot water
            SDL_FRect vapor = { 1.5 / 16 * width - 2 * Rp, 5.5 / 7 * height - 2 * Rp, 4 * Rp, 4 * Rp };
            SDL_SetRenderDrawColor(renderer, c.Cr, c.Cg, c.Cb, 100);
            DrawRectWidth(renderer, &vapor, Rn);                                                // vapor

            SDL_SetRenderDrawColor(renderer, c.Cr, c.Cg, c.Cb, 255);
            SDL_FRect ctrod = { 6.0 / 16 * width - Rp, 1.66667 / 7 * height, Rp * 2, 1.66667 / 7 * height };
            DrawRectWidth(renderer, &ctrod, Rn / 2);                                            // control rod
            SDL_FRect moderator = { 6.0 / 16 * width - Rp, 3.66667 / 7 * height, Rp * 2, 1.66667 / 7 * height };
            SDL_RenderFillRect(renderer, &moderator);                                           // graphite moderator

            SDL_SetRenderDrawColor(renderer, c.Ur, c.Ug, c.Ub, 255);
            FillCircle(renderer, 10.5 / 16 * width, 1.5 / 7 * height, 2 * Rp);                  // Uranium-235
            SDL_SetRenderDrawColor(renderer, c.Nonr, c.Nong, c.Nonb, 255);
            FillCircle(renderer, 10.5 / 16 * width, 2.5 / 7 * height, 2 * Rp);                  // non-fissile element
            SDL_SetRenderDrawColor(renderer, c.Xr, c.Xg, c.Xb, 255);
            FillCircle(renderer, 10.5 / 16 * width, 3.5 / 7 * height, 2 * Rp);                  // Xenon-135
        }
        SDL_FRect slownbut    = DrawButton(renderer, "slow neutron", font_menu, 3.5 / 16 * width, 1.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect fastnbut    = DrawButton(renderer, "fast neutron", font_menu, 3.5 / 16 * width, 2.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect coldwbut    = DrawButton(renderer, " cold water ", font_menu, 3.5 / 16 * width, 3.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect hotwbut     = DrawButton(renderer, " hot water  ", font_menu, 3.5 / 16 * width, 4.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect vaporbut    = DrawButton(renderer, "    vapor    ", font_menu, 3.5 / 16 * width, 5.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect ctlrodbut   = DrawButton(renderer, "control rod", font_menu, 8.0 / 16 * width, 2.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect modratorbut = DrawButton(renderer, " moderator ", font_menu, 8.0 / 16 * width, 4.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect Uranbut     = DrawButton(renderer, " Uranium ", font_menu, 12.5 / 16 * width, 1.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect nonfisbut   = DrawButton(renderer, "non-fissile", font_menu, 12.5 / 16 * width, 2.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect Xenonbut    = DrawButton(renderer, "Xenon-135", font_menu, 12.5 / 16 * width, 3.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect infobut     = DrawButton(renderer, " Reactor info ", font_menu, 12.5 / 16 * width, 4.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        SDL_FRect accinfobut = DrawButton(renderer, "accident info ", font_menu, 12.5 / 16 * width, 5.5 / 7 * height, c.fr, c.fg, c.fb, 255, help == 1);
        
        if (slown && submenu == 2){
            DrawText(renderer, "slow neutron", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Also called -- thermal neutron.\n"
                "Slow neutron can undergo fission reactions with Uranium-235 and other nuclear fission fuel.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (fastn && submenu == 2){
            DrawText(renderer, "fast neutron", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "The products of uranium-235 fission. "
                "When a neutron is released by fission reactions, they fly out for around 5% the speed of light. "
                "The speed is too fast for fission absorption, it turns out the chance of interaction is incredibly low. "
                "This is called the Nuclear coss section (the probability of reaction). "
                "So their speed must be reduced and turn them into slow (thermal) neutrons in order for fission reactions to occur efficiently.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (coldw && submenu == 2) {
            DrawText(renderer, "cold water", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Water can act as a neutron moderator, and at the same time, it can absorb some neutrons. "
                "When a neutron is in water, water will be heated. If overheated, "
                "water will evaporate and gone, and it will not absorb any neutrons until it cools off.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (hotw && submenu == 2) {
            DrawText(renderer, "hot water", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Water can act as a neutron moderator, and at the same time, it can absorb some neutrons. "
                "When a neutron is in water, water will be heated. "
                "If overheated, water will evaporate and gone, and it will not absorb any neutrons until it cools off.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (vapor && submenu == 2) {
            DrawText(renderer, "vapor", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Water can act as a neutron moderator, and at the same time, it can absorb some neutrons. "
                "When a neutron is in water, water will be heated. "
                "If overheated, water will evaporate and gone, and it will not absorb any neutrons until it cools off.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (ctlrod && submenu == 2) {
            DrawText(renderer, "control rod", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Control rods have the ability to absorb neutrons. "
                "Their main component is boron carbide, which can absorb both fast and slow neutrons. \n"
                "By inserting or withdrawing the control rods, "
                "the rate of nuclear fission in the fuel can be slowed down or accelerated.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (modrator && submenu == 2) {
            DrawText(renderer, "carbon moderator", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Moderator is something neutrons can scatter on and absorb some kinetic energy. "
                "In the RBMK reactor, all fuel rods are surrounded by graphite for morderation. "
                "Since fast neutrons have difficulty participating in fission reactions, "
                "the moderator rods slow them down into slow neutrons, "
                "thereby promoting the fission process in the fuel assembly.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (Uran && submenu == 2) {
            DrawText(renderer, "Uranium-235", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Uranium-235 has the property of undergoing induced fission. "
                "When it absorbs a neutron, "
                "it splits into two lighter daughter nuclei and releases two to four new neutrons.\n"
                "As the module isn't big enough, to sustain its enrichment, "
                "new Uranium-235 fuel will replace some non-fissle elements.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (nonfis && submenu == 2) {
            DrawText(renderer, "non-fissile elements", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "The products of uranium-235 fission. "
                "In the model of Uranium-235 fission, for the sake of simplicity, the two daughter nuclei are not explicitly shown. "
                "Instead, Uranium-235 and non-fissile elements are distinguished directly by color."
                "As the module isn't big enough, to sustain its enrichment, new Uranium-235 fuel will replace some non-fissle elements.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (Xen && submenu == 2) {
            DrawText(renderer, "Xenon-135", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Uranium-235 fission has a certain probability of producing Xenon-135. "
                "After absorbing a neutron, it transforms into non-fissile elements, "
                "which is called burning away Xenon, and can hinder the continuous fission of nuclear fuel. \n"
                "When there is an excessive amount of Xenon-135 in the fuel, this condition is referred to as xenon poisoning.";
            DrawParagraph(renderer, figstr, font_menu, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (info && submenu == 2) {
            DrawText(renderer, "RBMK-1000 reactor info", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "The RBMK-1000 is a type of nuclear reactor developed in the Soviet Union. "
                "It uses graphite as a moderator to slow down neutrons and light water as a coolant. "
                "The reactor is designed to produce electricity and can also be used to create plutonium for nuclear weapons. "
                "One of its key features is that it uses pressure tubes instead of a large pressure vessel, "
                "which allows it to be refueled while operating. However, the RBMK-1000 has some safety issues, "
                "such as a positive void coefficient, which can make the reactor unstable under certain conditions.";
            DrawParagraph(renderer, figstr, font, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.5);
        }
        if (accinfo && submenu == 2) {
            DrawText(renderer, "Chernobyl nuclear accident info", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            string figstr = "Stage1--Power Reduction to 20% :\n"
                "- The reactor power was reduced to 20% to prepare for a test, "
                "but this led to excess water evaporation and high Xenon poisoning levels.\n"
                "Stage2--Unexpected Power Drop to 1% :\n"
                "- The power unexpectedly dropped to 1% due to high water flow and significant Xenon poisoning.\n"
                "Stage3--Attempt to Increase Power :\n"
                "- Operators tried to increase power by removing control rods, but were limited to 7% due to excessive steam and Xenon poisoning.\n"
                "Stage4--Start of the Test :\n"
                "- The test began at 7% power anyway, with half the coolant circulation switched off, "
                "leading to more water evaporation and increased steam.\n"
                "Stage5--Loss of Control :\n"
                "- The scram button was pressed, but control rods got stuck, "
                "causing a power surge due to loss of coolant and graphite interactions, "
                "exacerbated by high steam and Xenon levels.";
            DrawParagraph(renderer, figstr, font, 0.05 * width, 0.25 * height, 0.9 * width, fontcolor, 0.2);
        }

        if (settings) {
            DrawText(renderer, "Settings", font_Title, 3.0 / 6 * width, 1.0 / 9 * height, fontcolor);
            DrawText(renderer, "resolution", font, 1.5 / 6 * width, 2.3 / 9 * height, fontcolor);
            DrawText(renderer, "U-235 enrichment", font, 1.5 / 6 * width, 4.0 / 9 * height, fontcolor);
            DrawText(renderer, "n emission rate", font, 1.5 / 6 * width, 5.0 / 9 * height, fontcolor);
            DrawText(renderer, "n absorb capability", font, 1.5 / 6 * width, 5.9 / 9 * height, fontcolor);
            DrawText(renderer, "of water", font, 1.5 / 6 * width, 6.2 / 9 * height, fontcolor);
            DrawText(renderer, "reactor power", font, 1.5 / 6 * width, 6.9 / 9 * height, fontcolor);
            DrawText(renderer, "(target number of n)", font, 1.5 / 6 * width, 7.2 / 9 * height, fontcolor);
            string Uenrichstr = to_string(Uenrich / 10) + "%";
            DrawText(renderer, Uenrichstr, font, 4.5 / 6 * width, 4.0 / 9 * height, fontcolor);
            string nemitstr = to_string((int)(log10(NeutronEmission) * 1.25)) + "." + to_string(((int)(log10(NeutronEmission) * 10)) % 10);
            DrawText(renderer, nemitstr, font, 4.5 / 6 * width, 5.0 / 9 * height, fontcolor);
            string nabsorbstr = to_string((int)(log10(WaterAbsorb) * 1.25)) + "." + to_string(((int)(log10(WaterAbsorb) * 10)) % 10);
            DrawText(renderer, nabsorbstr, font, 4.5 / 6 * width, 6.0 / 9 * height, fontcolor);
            string reactorpowerstr = to_string(TargetNqtt);
            DrawText(renderer, reactorpowerstr, font, 4.5 / 6 * width, 7.0 / 9 * height, fontcolor);
        }
        SDL_FRect resize1but = DrawButton(renderer, "1280 x 720 ", font, 2.5 / 6 * width, 2.3 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize2but = DrawButton(renderer, "1600 x 900 ", font, 3.5 / 6 * width, 2.3 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize3but = DrawButton(renderer, "1920 x 1080", font, 4.5 / 6 * width, 2.3 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize4but = DrawButton(renderer, "2560 x 1440", font, 1.5 / 6 * width, 2.8 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize5but = DrawButton(renderer, "2880 x 1800", font, 2.5 / 6 * width, 2.8 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize6but = DrawButton(renderer, "3840 x 2160", font, 3.5 / 6 * width, 2.8 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect resize7but = DrawButton(renderer, " full screen ", font, 4.5 / 6 * width, 2.8 / 9 * height, c.fr, c.fg, c.fb, 255, settings);
        SDL_FRect Uenrichbut = DrawSlide(renderer, 45, font, 3.3 / 6 * width, 4.0 / 9 * height, c.fr, c.fg, c.fb, 255, 0.001 * Uenrich, settings);
        SDL_FRect nemissionbut = DrawSlide(renderer, 45, font, 3.3 / 6 * width, 5.0 / 9 * height, c.fr, c.fg, c.fb, 255, log10(NeutronEmission) * 0.125, settings);
        SDL_FRect nabsorbbut = DrawSlide(renderer, 45, font, 3.3 / 6 * width, 6.0 / 9 * height, c.fr, c.fg, c.fb, 255, log10(WaterAbsorb) * 0.125, settings);
        SDL_FRect reactorpowerbut = DrawSlide(renderer, 45, font, 3.3 / 6 * width, 7.0 / 9 * height, c.fr, c.fg, c.fb, 255, (float)TargetNqtt / 400, settings);
        SDL_FRect resetbut = DrawButton(renderer, "                  Reset parameters                 ", font, 3.3 / 6 * width, 8.0 / 9 * height, c.fr, c.fg, c.fb, 255, settings);

        if (explode) {
            DrawText(renderer, "Reactor Exploded", font_Title, 0.5 * width, 0.5 * height, fontcolor);
            DrawText(renderer, "Please restart the reactor", font_menu, 0.5 * width, 0.6 * height, fontcolor);
        }



        while (SDL_PollEvent(&input)) {
            if (input.type == SDL_EVENT_QUIT) {
                running = false;
            }
            if (input.type == SDL_EVENT_KEY_DOWN && input.key.key == SDLK_RETURN && game) {
                pause = false;
            }
            if (input.type == SDL_EVENT_KEY_DOWN && input.key.key == SDLK_ESCAPE && game) {
                menu = true;
                game = false;
                pause = true;
            }
            else if (input.type == SDL_EVENT_KEY_DOWN && input.key.key == SDLK_ESCAPE && menu) {
                menu = false;
                game = true;
                pause = false;
            }
            else if (input.type == SDL_EVENT_KEY_DOWN && input.key.key == SDLK_ESCAPE && submenu) {
                if (submenu == 1) {
                    menu = true;
                }
                game = false;
                submenu--;
                restart = false;
                if (help > 0) {
                    help--;
                }
                settings = false;
                pause = true;
                slown = false;
                fastn = false;
                coldw = false;
                hotw = false;
                vapor = false;
                ctlrod = false;
                modrator = false;
                Uran = false;
                nonfis = false;
                Xen = false;
                info = false;
                accinfo = false;
                explode = false;
            }
            if (input.type == SDL_EVENT_KEY_DOWN && input.key.key == SDLK_SPACE && game) {
                autorod = !autorod;
            }
            if (input.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                float mouse_x = input.button.x;
                float mouse_y = input.button.y;

                if (mouse_x >= menubutton.x && mouse_x <= menubutton.x + menubutton.w &&
                    mouse_y >= menubutton.y && mouse_y <= menubutton.y + menubutton.h && game) {
                    menu = true;
                    game = false;
                    pause = true;
                }
                if (mouse_x >= pausebutton.x && mouse_x <= pausebutton.x + pausebutton.w &&
                    mouse_y >= pausebutton.y && mouse_y <= pausebutton.y + pausebutton.h && game) {
                    pause = !pause;
                }
                if (mouse_x >= autobutton.x && mouse_x <= autobutton.x + autobutton.w &&
                    mouse_y >= autobutton.y && mouse_y <= autobutton.y + autobutton.h && game) {
                    autorod = !autorod;
                    stop = false;
                }
                if (mouse_x >= stopbutton.x && mouse_x <= stopbutton.x + stopbutton.w &&
                    mouse_y >= stopbutton.y && mouse_y <= stopbutton.y + stopbutton.h && game) {
                    autorod = false;
                    stop = true;
                }

                if (mouse_x >= backbutton.x && mouse_x <= backbutton.x + backbutton.w &&
                    mouse_y >= backbutton.y && mouse_y <= backbutton.y + backbutton.h && menu) {
                    menu = false;
                    submenu = 0;
                    game = true;
                    pause = false;
                }
                if (mouse_x >= rerstartbutton.x && mouse_x <= rerstartbutton.x + rerstartbutton.w &&
                    mouse_y >= rerstartbutton.y && mouse_y <= rerstartbutton.y + rerstartbutton.h && menu) {
                    submenu = 0;
                    restart = true;
                    menu = false;
                    game = true;
                    pause = false;
                    stop = false;
                    autorod = true;
                }
                if (mouse_x >= accidentbutton.x && mouse_x <= accidentbutton.x + accidentbutton.w &&
                    mouse_y >= accidentbutton.y && mouse_y <= accidentbutton.y + accidentbutton.h && menu) {
                    if (accident == 0 || accident == 2) {
                        accident = 1 - accident;
                        menu = false;
                        game = true;
                        pause = false;
                        stop = false;
                    }
                }
                if (mouse_x >= helpbutton.x && mouse_x <= helpbutton.x + helpbutton.w &&
                    mouse_y >= helpbutton.y && mouse_y <= helpbutton.y + helpbutton.h && menu) {
                    submenu++;
                    menu = false;
                    game = false;
                    help ++;
                }
                if (mouse_x >= settingsbutton.x && mouse_x <= settingsbutton.x + settingsbutton.w &&
                    mouse_y >= settingsbutton.y && mouse_y <= settingsbutton.y + settingsbutton.h && menu) {
                    submenu++;
                    menu = false;
                    game = false;
                    settings = true;
                }
                if (mouse_x >= quitbutton.x && mouse_x <= quitbutton.x + quitbutton.w &&
                    mouse_y >= quitbutton.y && mouse_y <= quitbutton.y + quitbutton.h && menu) {
                    running = false;
                }

                if (mouse_x >= Xbutton.x && mouse_x <= Xbutton.x + Xbutton.w &&
                    mouse_y >= Xbutton.y && mouse_y <= Xbutton.y + Xbutton.h && submenu) {
                    if (submenu == 1) {
                        menu = true;
                    }
                    game = false;
                    submenu--;
                    restart = false;
                    if (help > 0) {
                        help--;
                    }
                    settings = false;
                    pause = true;
                    slown = false;
                    fastn = false;
                    coldw = false;
                    hotw = false;
                    vapor = false;
                    ctlrod = false;
                    modrator = false;
                    Uran = false;
                    nonfis = false;
                    Xen = false;
                    info = false;
                    accinfo = false;
                    explode = false;
                }
                if (mouse_x >= slownbut.x && mouse_x <= slownbut.x + slownbut.w &&
                    mouse_y >= slownbut.y && mouse_y <= slownbut.y + slownbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    slown = true;
                }
                if (mouse_x >= fastnbut.x && mouse_x <= fastnbut.x + fastnbut.w &&
                    mouse_y >= fastnbut.y && mouse_y <= fastnbut.y + fastnbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    fastn = true;
                }
                if (mouse_x >= coldwbut.x && mouse_x <= coldwbut.x + coldwbut.w &&
                    mouse_y >= coldwbut.y && mouse_y <= coldwbut.y + coldwbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    coldw = true;
                }
                if (mouse_x >= hotwbut.x && mouse_x <= hotwbut.x + hotwbut.w &&
                    mouse_y >= hotwbut.y && mouse_y <= hotwbut.y + hotwbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    hotw = true;
                }
                if (mouse_x >= vaporbut.x && mouse_x <= vaporbut.x + vaporbut.w &&
                    mouse_y >= vaporbut.y && mouse_y <= vaporbut.y + vaporbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    vapor = true;
                }
                if (mouse_x >= ctlrodbut.x && mouse_x <= ctlrodbut.x + ctlrodbut.w &&
                    mouse_y >= ctlrodbut.y && mouse_y <= ctlrodbut.y + ctlrodbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    ctlrod = true;
                }
                if (mouse_x >= modratorbut.x && mouse_x <= modratorbut.x + modratorbut.w &&
                    mouse_y >= modratorbut.y && mouse_y <= modratorbut.y + modratorbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    modrator = true;
                }
                if (mouse_x >= Uranbut.x && mouse_x <= Uranbut.x + Uranbut.w &&
                    mouse_y >= Uranbut.y && mouse_y <= Uranbut.y + Uranbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    Uran = true;
                }
                if (mouse_x >= nonfisbut.x && mouse_x <= nonfisbut.x + nonfisbut.w &&
                    mouse_y >= nonfisbut.y && mouse_y <= nonfisbut.y + nonfisbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    nonfis = true;
                }
                if (mouse_x >= Xenonbut.x && mouse_x <= Xenonbut.x + Xenonbut.w &&
                    mouse_y >= Xenonbut.y && mouse_y <= Xenonbut.y + Xenonbut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    Xen = true;
                }
                if (mouse_x >= infobut.x && mouse_x <= infobut.x + infobut.w &&
                    mouse_y >= infobut.y && mouse_y <= infobut.y + infobut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    info = true;
                }
                if (mouse_x >= accinfobut.x && mouse_x <= accinfobut.x + accinfobut.w &&
                    mouse_y >= accinfobut.y && mouse_y <= accinfobut.y + accinfobut.h && help == 1) {
                    submenu++;
                    help++;
                    menu = false;
                    game = false;
                    accinfo = true;
                }
                if (mouse_x >= resize1but.x && mouse_x <= resize1but.x + resize1but.w &&
                    mouse_y >= resize1but.y && mouse_y <= resize1but.y + resize1but.h && settings) {
                    resize = 1;
                }
                if (mouse_x >= resize2but.x && mouse_x <= resize2but.x + resize2but.w &&
                    mouse_y >= resize2but.y && mouse_y <= resize2but.y + resize2but.h && settings) {
                    resize = 2;
                }
                if (mouse_x >= resize3but.x && mouse_x <= resize3but.x + resize3but.w &&
                    mouse_y >= resize3but.y && mouse_y <= resize3but.y + resize3but.h && settings) {
                    resize = 3;
                }
                if (mouse_x >= resize4but.x && mouse_x <= resize4but.x + resize4but.w &&
                    mouse_y >= resize4but.y && mouse_y <= resize4but.y + resize4but.h && settings) {
                    resize = 4;
                }
                if (mouse_x >= resize5but.x && mouse_x <= resize5but.x + resize5but.w &&
                    mouse_y >= resize5but.y && mouse_y <= resize5but.y + resize5but.h && settings) {
                    resize = 5;
                }
                if (mouse_x >= resize6but.x && mouse_x <= resize6but.x + resize6but.w &&
                    mouse_y >= resize6but.y && mouse_y <= resize6but.y + resize6but.h && settings) {
                    resize = 6;
                }
                if (mouse_x >= resize7but.x && mouse_x <= resize7but.x + resize7but.w &&
                    mouse_y >= resize7but.y && mouse_y <= resize7but.y + resize7but.h && settings) {
                    resize = 7;
                }
                if (mouse_x >= resetbut.x && mouse_x <= resetbut.x + resetbut.w &&
                    mouse_y >= resetbut.y && mouse_y <= resetbut.y + resetbut.h && settings) {
                    reset = true;
                }
                if (mouse_x >= Uenrichbut.x && mouse_x <= Uenrichbut.x + Uenrichbut.w &&
                    mouse_y >= Uenrichbut.y && mouse_y <= Uenrichbut.y + Uenrichbut.h && settings) {
                    Uenrich = 1000.0 * (mouse_x - Uenrichbut.x) / Uenrichbut.w;
                    ReplaceRate = sqrt(1 + Uenrich / 200);
                }
                if (mouse_x >= nemissionbut.x && mouse_x <= nemissionbut.x + nemissionbut.w &&
                    mouse_y >= nemissionbut.y && mouse_y <= nemissionbut.y + nemissionbut.h && settings) {
                    NeutronEmission = pow(10, 0.08 * ((int)(((float)(mouse_x - nemissionbut.x) / nemissionbut.w) * 100)));
                }
                if (mouse_x >= nabsorbbut.x && mouse_x <= nabsorbbut.x + nabsorbbut.w &&
                    mouse_y >= nabsorbbut.y && mouse_y <= nabsorbbut.y + nabsorbbut.h && settings) {
                    WaterAbsorb = pow(10, 0.08 * ((int)(((float)(mouse_x - nabsorbbut.x) / nabsorbbut.w) * 100)));
                }
                if (mouse_x >= reactorpowerbut.x && mouse_x <= reactorpowerbut.x + reactorpowerbut.w &&
                    mouse_y >= reactorpowerbut.y && mouse_y <= reactorpowerbut.y + reactorpowerbut.h && settings) {
                    TargetNqtt = 400.0 * (mouse_x - reactorpowerbut.x) / reactorpowerbut.w;
                }

            }

        }


        SDL_RenderPresent(renderer);                      // show results
        SDL_Delay(16);                                    // frame restrict
        times++;
        if (times >= 18750) {
            times = 0;
        }

    }


    SDL_RenderClear(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();


    // free malloc
    Neutron* fr = head;
    while (fr != NULL) {
        Neutron* temp = fr->next;
        free(fr);
        fr = temp;
    }


    return 0;
}

