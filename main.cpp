
#include <SFML/Graphics.hpp> // Gestion des graphismes (Fenêtres, Sprites, Formes)
#include <vector>            // Tableaux dynamiques pour stocker les assets et positions
#include <map>               // Dictionnaire pour stocker les morceaux de monde (Chunks) générés
#include <set>               // Stockage des biomes terminés (valeurs uniques uniquement)
#include <random>            // Moteur de génération de nombres aléatoires (Mersenne Twister)
#include <cmath>             // Fonctions mathématiques (floor, pow, sqrt)
#include <cstdint>           // Types d'entiers standardisés (uint32_t)
#include <algorithm>         // Algorithmes de tri et de mélange (shuffle)
#include <ctime>             // Récupération du temps système pour la graine (seed)
#include <string>            // Manipulation de chaînes de caractères (noms des salles)

// --- CONFIGURATION GLOBALE ---
const int TILE_SIZE = 32;               // Taille d'une tuile (carré) en pixels
const int CHUNK_SIZE = 45;              // Un chunk fait 45x45 tuiles
const int CHUNKS_PER_BIOME_SIDE = 5;    // Un biome est une grille de 5x5 chunks
const int BIOME_SIZE_TUILES = CHUNK_SIZE * CHUNKS_PER_BIOME_SIDE; // Taille d'un biome en tuiles (225)

// Identification numérique des types de terrain
enum Tile { Wall = 0, Floor = 1, Door = 2 };

// Mémoire des biomes où le joueur a activé la "clé" du Boss
std::set<std::pair<int, int>> openedBiomes;

// --- CLASSES ET STRUCTURES ---

// Modèle pour définir une salle type (template)
class RoomAsset {
public:
    std::string name;   // Identifiant de la salle (BOSS, SHOP...)
    int width, height;  // Dimensions de la zone de sol intérieure
    sf::Color color;    // Couleur du sol de cette salle
    bool n, s, w, e;    // Disponibilité des ouvertures (Nord, Sud, Ouest, Est)
    bool isOrange;      // Flag pour la salle de secours (générée si aucune autre ne va)
};

// Stocke les coordonnées locales des salles importantes dans un biome
class BiomeInfo {
public:
    int bossX, bossY, healX, healY, shopX, shopY;
};

// --- LOGIQUE DE GÉNÉRATION PROCÉDURALE ---

// Calcule la couleur du biome selon sa position dans l'espace infini
sf::Color getBiomeColor(int globalX, int globalY) {
    // Calcul de l'index du biome (bx, by) en gérant les coordonnées négatives
    int bx = std::floor((float)globalX / BIOME_SIZE_TUILES);
    int by = std::floor((float)globalY / BIOME_SIZE_TUILES);
    
    // Hashage mathématique simple pour varier les couleurs selon les biomes
    int hash = std::abs((bx * 127 + by * 53) % 3);
    if (hash == 0) return sf::Color(225, 225, 225); // Biome Clair
    if (hash == 1) return sf::Color(15, 15, 20);    // Biome Sombre
    return sf::Color(100, 100, 105);                // Biome Gris
}

// Détermine l'emplacement des salles spéciales pour un biome donné via une graine unique
BiomeInfo getBiomeInfo(int bx, int by, uint32_t seed) {
    // On crée un générateur de hasard dédié uniquement à CE biome (déterminisme)
    std::mt19937 g(seed ^ (bx * 1357) ^ (by * 2468));
    std::vector<int> pos;
    for(int i=0; i<25; i++) { // Parcours des 25 slots du biome (5x5)
        int lx = i % 5; int ly = i / 5;
        // On évite de placer des salles spéciales sur les coins (réservés aux passages inter-biomes)
        if (!((lx == 0 || lx == 4) && (ly == 0 || ly == 4))) pos.push_back(i);
    }
    // On mélange les positions pour attribuer les rôles (Boss, Heal, Shop)
    std::shuffle(pos.begin(), pos.end(), g);
    return { pos[0]%5, pos[0]/5, pos[1]%5, pos[1]/5, pos[2]%5, pos[2]/5 }; 
}

// Catalogue des salles disponibles pour le générateur
std::vector<RoomAsset> getMyAssets() {
    return {
        // Nom, Larg, Haut, Couleur, N, S, W, E, estOrange
        {"BOSS", 35, 35, sf::Color::Red,       true, true, true, true, false},
        {"HEAL", 25, 25, sf::Color(144,238,144),true, true, true, true, false},
        {"SHOP", 25, 25, sf::Color::Yellow,    true, true, true, true, false},
        {"COIN", 20, 20, sf::Color(245, 245, 220),true, true, true, true, false},
        {"VERT", 40, 20, sf::Color(0, 255, 0),    true,  true,  false, false, false},
        {"BLEU", 20, 30, sf::Color(0, 0, 255),    false, false, true,  true,  false},
        {"MAUVE", 25, 25, sf::Color(128, 0, 128), false, true,  true,  false, false},
        {"NOIR", 25, 25, sf::Color(35, 35, 35),   true,  false, false, true,  false},
        {"BRUN", 30, 20, sf::Color(139, 69, 19),  true,  false, true,  true,  false},
        {"JAUNE", 20, 30, sf::Color(255, 255, 0), true,  true,  true,  false, false},
        {"MAGENTA", 20, 30, sf::Color(255, 0, 255),true,  true,  false, true,  false},
        {"ROSE", 10, 10, sf::Color(255, 105, 180),false, true,  false, false, false},
        {"ORANGE", 30, 30, sf::Color(255, 165, 0), false, false, false, false, true}
    };
}

// Vérifie si le chunk aux coordonnées (cx, cy) doit être une salle spéciale
int getSpecialRoomType(int cx, int cy, uint32_t seed) {
    int bx = std::floor((float)cx / CHUNKS_PER_BIOME_SIDE);
    int by = std::floor((float)cy / CHUNKS_PER_BIOME_SIDE);
    int lx = (cx % 5 + 5) % 5; int ly = (cy % 5 + 5) % 5; // Position relative dans le biome
    
    // Si c'est un des 4 coins du biome
    if ((lx == 0 || lx == 4) && (ly == 0 || ly == 4)) return 3; 
    
    BiomeInfo info = getBiomeInfo(bx, by, seed);
    if (lx == info.bossX && ly == info.bossY) return 0; // Salle BOSS
    if (lx == info.healX && ly == info.healY) return 1; // Salle HEAL
    if (lx == info.shopX && ly == info.shopY) return 2; // Salle SHOP
    return -1; // Salle normale
}

// Algorithme de connexion : décide si deux chunks adjacents partagent un couloir
bool checkConnection(int x1, int y1, int x2, int y2, uint32_t seed) {
    int bx1 = std::floor((float)x1 / CHUNKS_PER_BIOME_SIDE);
    int by1 = std::floor((float)y1 / CHUNKS_PER_BIOME_SIDE);
    int bx2 = std::floor((float)x2 / CHUNKS_PER_BIOME_SIDE);
    int by2 = std::floor((float)y2 / CHUNKS_PER_BIOME_SIDE);
    int lx1 = (x1 % 5 + 5) % 5; int ly1 = (y1 % 5 + 5) % 5;
    int lx2 = (x2 % 5 + 5) % 5; int ly2 = (y2 % 5 + 5) % 5;

    // SECURITE FRONTIERE : On force le passage entre les biomes via les "coins"
    if (bx1 != bx2 || by1 != by2) {
        auto isCoin = [](int lx, int ly) { return (lx == 0 || lx == 4) && (ly == 0 || ly == 4); };
        if (isCoin(lx1, ly1) || isCoin(lx2, ly2)) return true;
        return false;
    }

    // PATHFINDING VERS BOSS : On force les connexions sur l'axe du Boss pour garantir l'accès
    BiomeInfo b = getBiomeInfo(bx1, by1, seed);
    auto onPathToBoss = [&](int lx, int ly) { return (ly == b.bossY || lx == 0 || lx == 4); };
    if (onPathToBoss(lx1, ly1) && onPathToBoss(lx2, ly2)) {
        if (lx1 == lx2 && std::abs(ly1 - ly2) == 1) return true;
        if (ly1 == ly2 && std::abs(lx1 - lx2) == 1) return true;
    }

    // ALEATOIRE : Sinon, 45% de chances d'avoir une connexion
    int tx1 = x1, ty1 = y1, tx2 = x2, ty2 = y2;
    if (tx1 > tx2 || (tx1 == tx2 && ty1 > ty2)) { std::swap(tx1, tx2); std::swap(ty1, ty2); }
    std::mt19937 g(seed ^ (tx1 * 73856) ^ (ty1 * 19349) ^ (tx2 * 83492) ^ (ty2 * 43928));
    return (g() % 100 < 45); 
}

// --- CLASSE CHUNK (MOTEUR DE RENDU ET LOGIQUE LOCALE) ---

class Chunk {
public:
    Tile tiles[CHUNK_SIZE][CHUNK_SIZE];       // Grille logique des tuiles
    sf::Color colors[CHUNK_SIZE][CHUNK_SIZE]; // Grille des couleurs pour le rendu
    sf::VertexArray va;                       // Objet optimisé pour dessiner des milliers de triangles

    Chunk() {
        va.setPrimitiveType(sf::PrimitiveType::Triangles);
        va.resize(CHUNK_SIZE * CHUNK_SIZE * 6); // 6 sommets par tuile (2 triangles)
    }

    // Dessine du texte pixelisé en modifiant directement la grille de couleurs
    void drawText(const std::string& text, int centerX, int centerY) {
        sf::Color textColor = sf::Color::Black;
        auto plot = [&](int x, int y) { if(x >= 0 && x < CHUNK_SIZE && y >= 0 && y < CHUNK_SIZE) colors[x][y] = textColor; };
        
        // Logique de dessin lettre par lettre (B, O, S, S, H, E, A, L...)
        if (text == "BOSS") {
            for(int i=0; i<5; i++) plot(centerX-6, centerY-2+i); plot(centerX-5, centerY-2); plot(centerX-5, centerY); plot(centerX-5, centerY+2);
            for(int i=0; i<5; i++) { plot(centerX-2, centerY-2+i); plot(centerX, centerY-2+i); } plot(centerX-1, centerY-2); plot(centerX-1, centerY+2);
            for(int i=0; i<3; i++) { plot(centerX+2+i, centerY-2); plot(centerX+2+i, centerY); plot(centerX+2+i, centerY+2); } plot(centerX+2, centerY-1); plot(centerX+4, centerY+1);
            for(int i=0; i<3; i++) { plot(centerX+6+i, centerY-2); plot(centerX+6+i, centerY); plot(centerX+6+i, centerY+2); } plot(centerX+6, centerY-1); plot(centerX+8, centerY+1);
        } else if (text == "HEAL") {
            for(int i=0; i<5; i++) { plot(centerX-4, centerY-2+i); plot(centerX-2, centerY-2+i); } for(int i=0; i<3; i++) plot(centerX-4+i, centerY);
            for(int i=0; i<5; i++) plot(centerX, centerY-2+i); for(int i=0; i<3; i++) { plot(centerX+i, centerY-2); plot(centerX+i, centerY); plot(centerX+i, centerY+2); }
            for(int i=0; i<5; i++) { plot(centerX+4, centerY-2+i); plot(centerX+6, centerY-2+i); } for(int i=0; i<3; i++) { plot(centerX+4+i, centerY-2); plot(centerX+4+i, centerY); }
        } else if (text == "SHOP") {
            for(int i=0; i<3; i++) { plot(centerX-4+i, centerY-2); plot(centerX-4+i, centerY); plot(centerX-4+i, centerY+2); } plot(centerX-4, centerY-1); plot(centerX-2, centerY+1);
            for(int i=0; i<5; i++) { plot(centerX, centerY-2+i); plot(centerX+2, centerY-2+i); } plot(centerX+1, centerY);
            for(int i=0; i<5; i++) { plot(centerX+4, centerY-2+i); plot(centerX+6, centerY-2+i); } plot(centerX+5, centerY-2); plot(centerX+5, centerY+2);
            for(int i=0; i<5; i++) plot(centerX+8, centerY-2+i); for(int i=0; i<3; i++) { plot(centerX+8+i, centerY-2); plot(centerX+8+i, centerY); } plot(centerX+10, centerY-1);
        } else if (text == "COIN") {
            for(int i=0; i<5; i++) plot(centerX-4, centerY-2+i); for(int i=0; i<3; i++) { plot(centerX-4+i, centerY-2); plot(centerX-4+i, centerY+2); }
            for(int i=0; i<5; i++) { plot(centerX, centerY-2+i); plot(centerX+2, centerY-2+i); } plot(centerX+1, centerY-2); plot(centerX+1, centerY+2);
            for(int i=0; i<5; i++) plot(centerX+4, centerY-2+i);
            for(int i=0; i<5; i++) { plot(centerX+6, centerY-2+i); plot(centerX+10, centerY-2+i); } plot(centerX+7, centerY-1); plot(centerX+8, centerY); plot(centerX+9, centerY+1);
        }
    }

    // Construit le contenu du chunk (murs, salles, couloirs)
    void generate(int cx, int cy, uint32_t seed) {
        int bx = std::floor((float)cx / CHUNKS_PER_BIOME_SIDE);
        int by = std::floor((float)cy / CHUNKS_PER_BIOME_SIDE);
        int lx = (cx % 5 + 5) % 5; int ly = (cy % 5 + 5) % 5;
        bool currentOpened = openedBiomes.count({bx, by}); // Le biome est-il "fini" ?
        bool isCoinRoom = (lx == 0 || lx == 4) && (ly == 0 || ly == 4);

        // Analyse des connexions nécessaires avec les voisins
        bool reqN = checkConnection(cx, cy, cx, cy - 1, seed);
        bool reqS = checkConnection(cx, cy, cx, cy + 1, seed);
        bool reqW = checkConnection(cx, cy, cx - 1, cy, seed);
        bool reqE = checkConnection(cx, cy, cx + 1, cy, seed);

        auto assets = getMyAssets();
        RoomAsset chosen;
        int specialIdx = getSpecialRoomType(cx, cy, seed);
        
        // Sélection de la salle appropriée
        if (specialIdx != -1) chosen = assets[specialIdx];
        else {
            bool found = false;
            for (size_t i = 4; i < assets.size() - 1; ++i) {
                // On cherche une salle qui correspond aux besoins en ouvertures (N,S,W,E)
                if (assets[i].n == reqN && assets[i].s == reqS && assets[i].w == reqW && assets[i].e == reqE) {
                    chosen = assets[i]; found = true; break;
                }
            }
            if (!found) chosen = assets.back(); // Si rien ne va, on utilise la salle ORANGE (secours)
        }

        // SECURITE CAMELEON : Si c'est l'orange ou une spéciale, elle s'adapte aux couloirs
        if (chosen.isOrange || specialIdx != -1) {
            chosen.n = reqN; chosen.s = reqS; chosen.w = reqW; chosen.e = reqE;
        }

        // Remplissage initial avec le mur du biome
        sf::Color biomeBase = getBiomeColor(cx * CHUNK_SIZE, cy * CHUNK_SIZE);
        for(int x=0; x<CHUNK_SIZE; x++) for(int y=0; y<CHUNK_SIZE; y++) {
            tiles[x][y] = Wall; colors[x][y] = biomeBase;
        }

        // Placement du sol de la salle au centre du chunk
        int rx = (CHUNK_SIZE - chosen.width) / 2;
        int ry = (CHUNK_SIZE - chosen.height) / 2;
        for(int x=rx; x<rx+chosen.width; x++) for(int y=ry; y<ry+chosen.height; y++) {
            tiles[x][y] = Floor; colors[x][y] = chosen.color;
        }

        // Ecriture du nom si c'est une salle spéciale
        if (specialIdx != -1) drawText(chosen.name, CHUNK_SIZE/2, CHUNK_SIZE/2);
        
        // Indicateur visuel "Clé" pour le Boss (carré jaune au centre)
        if (specialIdx == 0 && !currentOpened) {
            for(int ox=-2; ox<=2; ox++) for(int oy=-2; oy<=2; oy++) colors[CHUNK_SIZE/2+ox][CHUNK_SIZE/2+oy] = sf::Color::Yellow;
        }

        // Fonction interne pour tracer les couloirs
        int mid = CHUNK_SIZE / 2;
        auto drawPath = [&](int x1, int y1, int x2, int y2, int dx, int dy) {
            // Vérifie si une porte doit être fermée (passage entre biomes non débloqués)
            bool doorClosed = !currentOpened && !openedBiomes.count({bx + dx, by + dy});
            int curX = x1, curY = y1;
            while (true) {
                bool atEdge = (curX == 0 || curX == CHUNK_SIZE-1 || curY == 0 || curY == CHUNK_SIZE-1);
                for(int ox=-1; ox<=1; ox++) for(int oy=-1; oy<=1; oy++) { // Largeur du couloir (3 tuiles)
                    int tx = curX + ox, ty = curY + oy;
                    if(tx >= 0 && tx < CHUNK_SIZE && ty >= 0 && ty < CHUNK_SIZE) {
                        // On place une porte si on est à la bordure d'un coin de biome fermé
                        if (doorClosed && isCoinRoom && (dx != 0 || dy != 0) && atEdge) tiles[tx][ty] = Door;
                        else tiles[tx][ty] = Floor;
                        // Coloration : Marron pour la porte, Gris pour le couloir
                        colors[tx][ty] = (tiles[tx][ty] == Door) ? sf::Color(139,69,19) : sf::Color(130,130,135);
                    }
                }
                if (curX == x2 && curY == y2) break;
                if (curX != x2) curX += (x2 > curX ? 1 : -1);
                else curY += (y2 > curY ? 1 : -1);
            }
        };

        // Tracé des chemins vers les bords selon les ouvertures de la salle
        if (chosen.n) drawPath(mid, ry, mid, 0, 0, (ly == 0 ? -1 : 0));
        if (chosen.s) drawPath(mid, ry + chosen.height - 1, mid, CHUNK_SIZE - 1, 0, (ly == 4 ? 1 : 0));
        if (chosen.w) drawPath(rx, mid, 0, mid, (lx == 0 ? -1 : 0), 0);
        if (chosen.e) drawPath(rx + chosen.width - 1, mid, CHUNK_SIZE - 1, mid, (lx == 4 ? 1 : 0), 0);

        // REMPLISSAGE DU VERTEX ARRAY POUR LE RENDU GPU
        for(int x=0; x<CHUNK_SIZE; x++) for(int y=0; y<CHUNK_SIZE; y++) {
            int i = (x + y * CHUNK_SIZE) * 6;
            float px = (float)(cx * CHUNK_SIZE + x) * TILE_SIZE;
            float py = (float)(cy * CHUNK_SIZE + y) * TILE_SIZE;
            
            // On définit les positions des 6 points (2 triangles) qui forment un carré
            va[i+0].position = {px, py}; va[i+1].position = {px+TILE_SIZE, py};
            va[i+2].position = {px+TILE_SIZE, py+TILE_SIZE}; va[i+3].position = {px, py};
            va[i+4].position = {px+TILE_SIZE, py+TILE_SIZE}; va[i+5].position = {px, py+TILE_SIZE};
            
            // On applique la couleur à chaque sommet
            for(int k=0; k<6; k++) va[i+k].color = colors[x][y];
        }
    }
};

// --- PHYSIQUE ET COLLISIONS ---

// Vérifie si un mouvement vers (nx, ny) est possible
bool canMove(float nx, float ny, std::map<std::pair<int, int>, Chunk>& world) {
    float r = 10.0f; // Rayon du joueur pour la collision
    // On vérifie 4 points autour du joueur pour une collision "carrée"
    float pts[4][2] = {{nx-r, ny-r}, {nx+r, ny-r}, {nx-r, ny+r}, {nx+r, ny+r}};
    for(int i=0; i<4; i++) {
        int tx = std::floor(pts[i][0] / TILE_SIZE);
        int ty = std::floor(pts[i][1] / TILE_SIZE);
        int cx = std::floor((float)tx / CHUNK_SIZE);
        int cy = std::floor((float)ty / CHUNK_SIZE);
        int lx = (tx % CHUNK_SIZE + CHUNK_SIZE) % CHUNK_SIZE;
        int ly = (ty % CHUNK_SIZE + CHUNK_SIZE) % CHUNK_SIZE;
        
        // Si le chunk existe et que la tuile est un mur ou une porte fermée
        if (world.count({cx, cy})) {
            Tile t = world[{cx, cy}].tiles[lx][ly];
            if (t == Wall || t == Door) return false;
        }
    }
    return true;
}

// --- MAIN (POINT D'ENTRÉE) ---

int main() {
    uint32_t seed = (uint32_t)time(NULL); // Graine unique basée sur l'horloge système
    sf::RenderWindow window(sf::VideoMode::getDesktopMode(), "Labyrinth - Class & Cameleon", sf::State::Fullscreen);
    window.setFramerateLimit(60);
    
    // Le "monde" est une carte de Chunks, indexée par leurs coordonnées (x, y)
    std::map<std::pair<int, int>, Chunk> world;
    
    // Position du joueur initialement au centre du chunk (0,0)
    sf::Vector2f pPos = {(CHUNK_SIZE*TILE_SIZE)/2.f, (CHUNK_SIZE*TILE_SIZE)/2.f};
    
    // Caméra de jeu
    sf::View view(sf::FloatRect({0, 0}, {(float)window.getSize().x, (float)window.getSize().y}));

    while (window.isOpen()) {
        // GESTION DES EVENEMENTS
        while (auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>() || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Escape)) 
                window.close();
        }
        
        // GESTION DES ENTREES CLAVIER
        sf::Vector2f move(0, 0);
        float speed = 12.0f;
        if(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Z)) move.y -= speed;
        if(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) move.y += speed;
        if(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Q)) move.x -= speed;
        if(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) move.x += speed;

        // COLLISIONS (Glissement sur les murs en testant X et Y séparément)
        if (canMove(pPos.x + move.x, pPos.y, world)) pPos.x += move.x;
        if (canMove(pPos.x, pPos.y + move.y, world)) pPos.y += move.y;

        // CALCUL DU CHUNK ET BIOME ACTUEL
        int ccx = std::floor(pPos.x / (CHUNK_SIZE * TILE_SIZE));
        int ccy = std::floor(pPos.y / (CHUNK_SIZE * TILE_SIZE));
        int bx = std::floor((float)ccx / CHUNKS_PER_BIOME_SIDE);
        int by = std::floor((float)ccy / CHUNKS_PER_BIOME_SIDE);

        // MECANIQUE DE LA CLE (Salle du Boss)
        if (getSpecialRoomType(ccx, ccy, seed) == 0 && !openedBiomes.count({bx, by})) {
            // Position précise du centre de la salle du Boss
            sf::Vector2f kP = { (float)(ccx * CHUNK_SIZE + CHUNK_SIZE/2) * TILE_SIZE + 16, (float)(ccy * CHUNK_SIZE + CHUNK_SIZE/2) * TILE_SIZE + 16 };
            // Si le joueur est assez proche (35 pixels)
            if (std::sqrt(std::pow(pPos.x - kP.x, 2) + std::pow(pPos.y - kP.y, 2)) < 35.0f) {
                openedBiomes.insert({bx, by}); // On débloque le biome
                // On régénère les chunks alentours pour ouvrir les portes marrons
                for(int x=ccx-6; x<=ccx+6; x++) for(int y=ccy-6; y<=ccy+6; y++) 
                    if (world.count({x,y})) world[{x,y}].generate(x,y,seed);
            }
        }

        // GENERATION DES CHUNKS VOISINS (Auto-chargement 3x3 autour du joueur)
        for(int x=ccx-1; x<=ccx+1; x++) for(int y=ccy-1; y<=ccy+1; y++) 
            if(!world.count({x,y})) world[{x,y}].generate(x,y,seed);

        // RENDU FINAL
        view.setCenter(pPos); // La caméra suit le joueur
        window.setView(view); 
        window.clear(sf::Color::Black);
        
        // Dessin des chunks visibles uniquement (optimisation de distance)
        for(auto& [coords, chunk] : world) 
            if(std::abs(coords.first - ccx) <= 2 && std::abs(coords.second - ccy) <= 2) 
                window.draw(chunk.va);
        
        // Dessin du joueur (Cercle Cyan)
        sf::CircleShape p(15, 30); p.setOrigin({15,15}); p.setPosition(pPos); p.setFillColor(sf::Color::Cyan);
        window.draw(p); 
        
        window.display();
    }
    return 0;
}