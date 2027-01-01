# Native Linux workstation entry points. See docs/BUILDING.md for SDK setup.
TOOLS ?= $(HOME)/ps5-tools
.PHONY: doctor app check build-only deploy verify

doctor:
	bash scripts/doctor.sh

app check:
	"$(TOOLS)/movian-build.sh"

build-only:
	"$(TOOLS)/movian-build.sh" build-only

# Read-only checksum comparison. Transfers and launches use PS5Upload MCP.
deploy:
	bash scripts/deploy.sh --check

verify:
	bash scripts/deploy.sh --verify
