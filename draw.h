// draw.h
#pragma once
#include <iostream>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <string>
#include <sstream>

using namespace std;


void DrawCircle(SDL_Renderer* renderer, int cx, int cy, int radius) {
    int x = radius, y = 0, err = 0;
    while (x >= y) {
        SDL_RenderPoint(renderer, cx + x, cy + y);
        SDL_RenderPoint(renderer, cx + y, cy + x);
        SDL_RenderPoint(renderer, cx - y, cy + x);
        SDL_RenderPoint(renderer, cx - x, cy + y);
        SDL_RenderPoint(renderer, cx - x, cy - y);
        SDL_RenderPoint(renderer, cx - y, cy - x);
        SDL_RenderPoint(renderer, cx + y, cy - x);
        SDL_RenderPoint(renderer, cx + x, cy - y);
        y++;
        if (err <= 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

void FillCircle(SDL_Renderer* renderer, int cx, int cy, int radius) {
    for (int y = -radius; y <= radius; y++) {
        int dx = (int)sqrt(radius * radius - y * y);
        SDL_RenderLine(renderer, cx - dx, cy + y, cx + dx, cy + y);
    }
}

void DrawRectWidth(SDL_Renderer* renderer, const SDL_FRect* rect, int border_width) {
    for (int i = 0; i < border_width; ++i) {
        SDL_FRect offset_rect = {
            rect->x + i,
            rect->y + i,
            rect->w - 2.0f * i,
            rect->h - 2.0f * i
        };
        if (offset_rect.w <= 0 || offset_rect.h <= 0) {
            break;
        }
        SDL_RenderRect(renderer, &offset_rect);
    }
}

void DrawCircleWidth(SDL_Renderer* renderer, int cx, int cy, int radius, int width) {
    if (width <= 0 || radius <= 0) return;
    for (int i = 0; i < width; ++i) {
        int current_radius = radius - i;
        if (current_radius <= 0) break;
        DrawCircle(renderer, cx, cy, current_radius);
    }
}

void DrawText(SDL_Renderer* renderer, string text, TTF_Font* font, float x, float y, SDL_Color color) {
    size_t len = text.length();
    SDL_Surface* surf = TTF_RenderText_Solid(font, text.c_str(), len, color);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    float w, h;
    SDL_GetTextureSize(tex, &w, &h);
    SDL_FRect dst = { x - w / 2, y - h / 2, w, h };
    SDL_RenderTexture(renderer, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
    SDL_DestroySurface(surf);
}

SDL_FRect DrawButton(SDL_Renderer* renderer, string text, TTF_Font* font, float x, float y, int r, int g, int b, int trans, bool ifdraw) {
    SDL_Color Color = { r,g,b,trans };
    
    size_t len = text.length();
    SDL_Surface* surf = TTF_RenderText_Solid(font, text.c_str(), len, Color);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    float w, h;
    SDL_GetTextureSize(tex, &w, &h);
    SDL_FRect dst = { x - w / 2, y - h / 2, w, h };
    if (ifdraw) {
        SDL_RenderTexture(renderer, tex, nullptr, &dst);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroySurface(surf);

    SDL_FRect rect = { x - w * 0.52, y - h * 0.52, w * 1.04, h * 1.04 };
    SDL_SetRenderDrawColor(renderer, r, g, b, trans);
    if (ifdraw) {
        DrawRectWidth(renderer, &rect, 2);
    }
    return rect;

}

SDL_FRect DrawSlide(SDL_Renderer* renderer, int spaces, TTF_Font* font, float x, float y, int r, int g, int b, int trans, float proportion, bool ifdraw) {
    SDL_Color Color = { r,g,b,trans };

    string text = "\0";
    for (; spaces > 0; spaces--) {
        text += " ";
    }
    size_t len = text.length();
    SDL_Surface* surf = TTF_RenderText_Solid(font, text.c_str(), len, Color);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    float w, h;
    SDL_GetTextureSize(tex, &w, &h);
    SDL_FRect dst = { x - w / 2, y - h / 2, w, h };
    if (ifdraw) {
        SDL_RenderTexture(renderer, tex, nullptr, &dst);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroySurface(surf);

    SDL_FRect slide = { x - w * 0.5 + w * proportion, y - h * 0.5, w * 0.02, h };
    SDL_SetRenderDrawColor(renderer, r, g, b, trans);
    if (ifdraw) {
        SDL_RenderFillRect(renderer, &slide);
    }

    SDL_FRect rect = { x - w * 0.5, y - h * 0.5, w, h };
    SDL_SetRenderDrawColor(renderer, r, g, b, trans);
    if (ifdraw) {
        DrawRectWidth(renderer, &rect, 2);
    }
    return rect;

}

void DrawParagraph(SDL_Renderer* renderer, const std::string& text, TTF_Font* font, float x, float y, float max_width, SDL_Color color, float line_spacing = 0.2) {
    std::istringstream stream(text);
    std::string paragraph;
    float current_y = y;

    while (std::getline(stream, paragraph)) {
        std::istringstream word_stream(paragraph);
        std::string word, line;

        while (word_stream >> word) {
            std::string test_line = line.empty() ? word : line + " " + word;
            size_t len = test_line.length();

            SDL_Surface* test_surf = TTF_RenderText_Solid(font, test_line.c_str(), len, color);
            if (!test_surf) break;
            float w = (float)test_surf->w;
            SDL_DestroySurface(test_surf);

            if (w > max_width && !line.empty()) {
                // draw present line
                size_t line_len = line.length();
                SDL_Surface* surf = TTF_RenderText_Solid(font, line.c_str(), line_len, color);
                SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
                float tw, th;
                SDL_GetTextureSize(tex, &tw, &th);
                SDL_FRect dst = { x, current_y, tw, th };
                SDL_RenderTexture(renderer, tex, nullptr, &dst);
                SDL_DestroyTexture(tex);
                SDL_DestroySurface(surf);

                current_y += (line_spacing + 1) * th;
                line = word;
            }
            else {
                line = test_line;
            }
        }

        if (!line.empty()) {
            size_t line_len = line.length();
            SDL_Surface* surf = TTF_RenderText_Solid(font, line.c_str(), line_len, color);
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
            float tw, th;
            SDL_GetTextureSize(tex, &tw, &th);
            SDL_FRect dst = { x, current_y, tw, th };
            SDL_RenderTexture(renderer, tex, nullptr, &dst);
            SDL_DestroyTexture(tex);
            SDL_DestroySurface(surf);

            current_y += (line_spacing + 1) * th;
        }

        current_y += line_spacing;
    }
}

#pragma once
