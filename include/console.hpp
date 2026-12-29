#pragma once
#include "forwarder.hpp"

namespace octet {

class ConsoleService final : public Service {
public:
    ConsoleService();
    ~ConsoleService() override;
    Id runningProgram() override;
    Language systemLanguage() override;
    Error lookupMany(Medium medium, const Id* ids, unsigned count, Stamp* out) override;
    Space space(Tab tab) override;
    Error list(Medium medium, std::vector<Id>& ids) override;
    Error lookup(Key key, Stamp& stamp) override;
    void metadata(Title& title) override;
    Error removeUserTitle(Key key) override;
    Error removeSystemTitle(Key key) override;
    bool save(const Options& options) override;
    Options load() const;
    SdForwarders* forwarders() override;

private:
    Error initError = 0;
    bool romfsReady = false;
    SdForwarders sd;
    bool readIcon(Title& title);
};

} // namespace octet
