// music.cpp -- plays the game's music to a file with the platform layer's
// player (plat/nolfplat_music.cpp), as the engine's music manager would.
//
//   clang++ -std=c++17 -O2 -Inative/plat -DNOLF_MUSICTEST native/tests/music.cpp -o music
//   music <directory with BADGUY.TXT and the rest> <seconds> <out.wav> <intensity>[@seconds[!]] ...
//
// <intensity>@<s> changes to it after so many seconds, with the control
// file's transition; "m:<style>:<motif>@<s>" plays a motif then. File names
// in the directory are in capitals. NOLF_MUSICLOG=1 tells what is played.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include "../plat/nolfplat_music.cpp"

#include <fstream>
#include <iterator>
#include <sstream>

static std::string s_Dir;
static std::map<std::string, int> s_Loaded;

static std::string Upper(std::string s) { for (char& c : s) c = (char)toupper(c); return s; }

static void FindRefs(const uint8_t* p, size_t n, std::vector<std::string>& out)
{
    for (size_t at = 0; at + 8 <= n;)
    {
        uint32_t id, len;
        memcpy(&id, p + at, 4);
        memcpy(&len, p + at + 4, 4);
        size_t have = std::min<size_t>(len, n - at - 8);
        if (id == ID("LIST") || id == ID("RIFF"))
        {
            uint32_t t;
            memcpy(&t, p + at + 8, 4);
            if (t == ID("DMRF"))
            {
                std::string f;
                Chunk{ 0, (uint32_t)have - 4, p + at + 12, true }.Each([&](const Chunk& c) { if (c.nID == ID("file")) f = Plain(c.Text()); });
                out.push_back(f);
            }
            else
                FindRefs(p + at + 12, have - 4, out);
        }
        at += 8 + (size_t)len + (len & 1);
    }
}

static int LoadFile(std::string sName)
{
    sName = Upper(sName);
    auto it = s_Loaded.find(sName);
    if (it != s_Loaded.end())
        return it->second;
    std::ifstream f(s_Dir + "/" + sName, std::ios::binary);
    std::vector<char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::string ext = sName.substr(sName.rfind('.') + 1);
    int kind = ext == "DLS" ? MUS_COLLECTION : ext == "STY" ? MUS_STYLE : MUS_SEGMENT;
    std::vector<std::string> names;
    if (kind != MUS_COLLECTION)
        FindRefs((const uint8_t*)d.data(), d.size(), names);
    std::vector<int> refs;
    for (auto& n : names)
        refs.push_back(n.empty() ? 0 : LoadFile(n));
    int id = d.empty() ? 0 : mus_Load(kind, d.data(), (int)d.size(), refs.data(), (int)refs.size());
    if (!id)
        fprintf(stderr, "cannot load %s\n", sName.c_str());
    return s_Loaded[sName] = id;
}

int main(int argc, char** argv)
{
    if (argc < 5)
        return 2;
    s_Dir = argv[1];
    std::string ctl = s_Dir.substr(s_Dir.rfind('/') + 1) + ".TXT", line;
    struct Intensity { int loops, next; std::vector<int> segs; };
    std::map<int, Intensity> ints;
    std::map<std::pair<int, int>, std::pair<int, int>> trans;
    float rev[4] = { 0, -10, 1000, 0.001f };
    bool  on = false;
    std::ifstream f(s_Dir + "/" + ctl);
    while (std::getline(f, line))
    {
        line = line.substr(0, line.find(';'));
        for (char& c : line) if (c == ',' || c == '\r' || c == '\t') c = ' ';
        std::istringstream s(line);
        std::string k, w;
        s >> k;
        if (k == "STYLE") { s >> w; LoadFile(w); }
        else if (k == "BAND")
        {
            s >> w; int st = LoadFile(w); s >> w;
            std::u16string n(w.begin(), w.end());
            int b = mus_StyleBand(st, (const unsigned short*)n.c_str());
            if (!b) fprintf(stderr, "no band %s\n", w.c_str());
            mus_Play(mus_BandSegment(b), SEGF_SECONDARY);
        }
        else if (k == "REVERB") { s >> w; on = Upper(w) == "ON"; }
        else if (k == "REVERBINGAIN") s >> rev[0];
        else if (k == "REVERBMIX") s >> rev[1];
        else if (k == "REVERBTIME") s >> rev[2];
        else if (k == "INTENSITY") { int n; Intensity i; s >> n >> i.loops >> i.next; while (s >> w) i.segs.push_back(LoadFile(w)); ints[n] = i; }
        else if (k == "TRANSITION") { int a, b; std::string e, m; s >> a >> b >> e >> m; int seg = s >> w ? LoadFile(w) : 0;
            trans[{ a, b }] = { e == "IMMEDIATE" ? 0 : e == "BEAT" ? SEGF_BEAT : e == "SEGMENT" ? SEGF_QUEUE : SEGF_MEASURE, seg }; }
    }
    mus_SetReverb(on, rev[0], rev[1], rev[2], rev[3]);
    struct Do { double at; std::string what; };
    std::vector<Do> todo;
    for (int i = 4; i < argc; i++)
    {
        std::string a = argv[i];
        size_t p = a.find('@');
        todo.push_back(Do{ p == std::string::npos ? 0 : atof(a.c_str() + p + 1), a.substr(0, p) });
    }
    const int RATE = 44100;
    int total = (int)(atof(argv[2]) * RATE), cur = 0;
    std::vector<int> queue;                 // the intensity's segments, over and over
    size_t next = 0;
    std::vector<float> out(total * 2, 0.0f);
    for (int at = 0; at < total;)
    {
        for (auto& d : todo)
            if (d.at >= 0 && d.at * RATE <= at)
            {
                d.at = -1;
                if (d.what[0] == 'm')
                {
                    size_t c = d.what.find(':', 2);
                    std::string m = d.what.substr(c + 1);
                    std::u16string n(m.begin(), m.end());
                    int seg = mus_StyleMotif(LoadFile(d.what.substr(2, c - 2)), (const unsigned short*)n.c_str());
                    if (!seg) fprintf(stderr, "no motif %s\n", m.c_str());
                    mus_Play(seg, SEGF_SECONDARY | SEGF_BEAT);
                    continue;
                }
                int n = atoi(d.what.c_str());
                auto t = trans.count({ cur, n }) ? trans[{ cur, n }] : std::make_pair((int)SEGF_MEASURE, 0);
                queue = ints[n].segs;
                next = 0;
                if (t.second)
                    mus_Play(t.second, t.first);
                else if (!queue.empty())
                    mus_Play(queue[next++], t.first);
                cur = n;
            }
        int st, w;
        while ((w = mus_Notification(&st)))
            if (w == MUS_ALMOSTEND && !queue.empty())
            {
                if (next >= queue.size())
                {
                    if (ints[cur].next) { cur = ints[cur].next; queue = ints[cur].segs; }
                    next = 0;
                }
                mus_Play(queue[next++], SEGF_QUEUE);
            }
        int n = std::min(1024, total - at);
        mus_Mix(&out[at * 2], n, RATE);
        at += n;
    }
    float peak = 0; double sum = 0; int over = 0;
    std::vector<int16_t> pcm(out.size());
    for (size_t i = 0; i < out.size(); i++)
    {
        peak = std::max(peak, fabsf(out[i]));
        over += fabsf(out[i]) > 1;
        sum += out[i] * out[i];
        pcm[i] = (int16_t)(std::min(std::max(out[i], -1.0f), 1.0f) * 32767);
    }
    printf("peak %.2f, rms %.3f, %d of %zu over\n", peak, sqrt(sum / out.size()), over, out.size());
    FILE* w = fopen(argv[3], "wb");
    uint32_t h[11] = { ID("RIFF"), 36 + (uint32_t)pcm.size() * 2, ID("WAVE"), ID("fmt "), 16, 1 | 2 << 16, RATE, RATE * 4, 4 | 16 << 16, ID("data"), (uint32_t)pcm.size() * 2 };
    fwrite(h, 1, 44, w);
    fwrite(pcm.data(), 2, pcm.size(), w);
    fclose(w);
}
