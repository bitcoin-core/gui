// Copyright (c) 2026-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/test/rpcwallettests.h>

#include <interfaces/chain.h>
#include <interfaces/node.h>
#include <interfaces/wallet.h>
#include <qt/rpcconsole.h>
#include <rpc/protocol.h>
#include <rpc/server.h>
#include <test/util/setup_common.h>
#include <tinyformat.h>
#include <univalue.h>
#include <validation.h>
#include <wallet/context.h>
#include <wallet/test/util.h>
#include <wallet/wallet.h>

#include <QString>
#include <QTest>

#include <memory>
#include <optional>
#include <string>

using wallet::AddWallet;
using wallet::CreateMockableWalletDatabase;
using wallet::CWallet;
using wallet::GetWallets;
using wallet::RemoveWallet;
using wallet::WALLET_FLAG_DESCRIPTORS;
using wallet::WalletContext;

namespace {

std::shared_ptr<CWallet> MakeWallet(interfaces::Node& node, const std::string& name)
{
    std::shared_ptr<CWallet> wallet = std::make_shared<CWallet>(node.context()->chain.get(), name, CreateMockableWalletDatabase());
    LOCK(wallet->cs_wallet);
    wallet->SetWalletFlag(WALLET_FLAG_DESCRIPTORS);
    wallet->SetupDescriptorScriptPubKeyMans();
    const CBlockIndex* tip = WITH_LOCK(node.context()->chainman->GetMutex(), return node.context()->chainman->ActiveChain().Tip());
    wallet->SetLastBlockProcessed(tip->nHeight, tip->GetBlockHash());
    return wallet;
}

/** Run a console command line and describe the outcome in one string. */
std::string Run(interfaces::Node& node, const std::string& command, const std::optional<QString>& wallet_name)
{
    std::string result;
    try {
        if (!RPCConsole::RPCExecuteCommandLine(node, result, command, nullptr, wallet_name)) return "parse error";
        return "ok:" + result;
    } catch (const UniValue& e) {
        return "rpc error " + e["code"].write() + ": " + e["message"].write();
    } catch (const std::exception& e) {
        return std::string{"exception: "} + e.what();
    }
}

} // namespace


// The console routes a command through the /wallet/<name> URI of the selected
// wallet. The default wallet's name is the empty string, and that must still be
// routed, not treated as missing if it is selected among several loaded wallets.
void RPCWalletTests::defaultWalletRouting()
{
    TestingSetup test;
    auto wallet_loader = interfaces::MakeWalletLoader(*test.m_node.chain, *Assert(test.m_node.args));
    test.m_node.wallet_loader = wallet_loader.get();
    m_node.setContext(&test.m_node);

    // Warm up the server so the RPC table will accept commands.
    wallet_loader->registerRpcs();
    if (RPCIsInWarmup(nullptr)) SetRPCWarmupFinished();

    // Make the default wallet with the empty string name
    const std::shared_ptr<CWallet> default_wallet = MakeWallet(m_node, "");
    // Make a second wallet that competes with the first one for routing
    const std::shared_ptr<CWallet> other_wallet = MakeWallet(m_node, "other");
    // Make a third wallet whose name must be percent-encoded in the URI. The
    // literal "%25" would decode to a bare "%" if the console sent it raw.
    const std::string encoded_name = "my wallet/50%25";
    const std::shared_ptr<CWallet> encoded_wallet = MakeWallet(m_node, encoded_name);

    WalletContext& context = *wallet_loader->context();
    const bool added_default = AddWallet(context, default_wallet);
    const bool added_other = AddWallet(context, other_wallet);
    const bool added_encoded = AddWallet(context, encoded_wallet);
    const size_t loaded = GetWallets(context).size();

    // The null case
    const std::string no_wallet = Run(m_node, "getwalletinfo", std::nullopt);
    // The default/empty string case
    const std::string via_default = Run(m_node, "getwalletinfo()[walletname]", QString{});
    // The named wallet case
    const std::string via_other = Run(m_node, "getwalletinfo()[walletname]", QString{"other"});
    // The percent-encoded name case: the name must survive the URI round trip
    const std::string via_encoded = Run(m_node, "getwalletinfo()[walletname]", QString::fromStdString(encoded_name));

    // Unregister before asserting so a failure doesn't leave wallets behind.
    RemoveWallet(context, encoded_wallet, /*load_on_start=*/std::nullopt);
    RemoveWallet(context, other_wallet, /*load_on_start=*/std::nullopt);
    RemoveWallet(context, default_wallet, /*load_on_start=*/std::nullopt);

    // Clear the pointers into this test's node and loader before they are destroyed.
    m_node.setContext(nullptr);
    test.m_node.wallet_loader = nullptr;

    QVERIFY(added_default);
    QVERIFY(added_other);
    QVERIFY(added_encoded);
    QCOMPARE(loaded, size_t{3});

    // With no wallet selected the node cannot choose between the loaded wallets.
    QVERIFY2(no_wallet.starts_with(strprintf("rpc error %d:", RPC_WALLET_NOT_SPECIFIED)), no_wallet.c_str());

    // Selecting the default wallet, whose name is empty, must reach it.
    QVERIFY2(via_default == "ok:", via_default.c_str());
    QVERIFY2(via_other == "ok:other", via_other.c_str());
    QVERIFY2(via_encoded == "ok:" + encoded_name, via_encoded.c_str());
}
