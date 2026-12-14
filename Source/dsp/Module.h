#pragma once

// Gemeinsame Schnittstelle aller Klangmodule. Verarbeitung in double (wie Airwindows).
// Regeln fuer den Audio-Thread: in process() und reset() KEINE Speicherreservierung,
// keine Locks, keine Systemaufrufe. Speicher wird nur in prepare() angelegt.
class MojoModule
{
public:
    virtual ~MojoModule() = default;

    // sampleRate ist die tatsaechliche Verarbeitungsrate (bei Oversampling die erhoehte).
    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;
    virtual void process (double* left, double* right, int numSamples) = 0;
};

// Platzhalter fuer noch nicht eingebaute Module: reicht unveraendert durch.
class PassThroughModule final : public MojoModule
{
public:
    void prepare (double, int) override {}
    void reset() override {}
    void process (double*, double*, int) override {}
};
