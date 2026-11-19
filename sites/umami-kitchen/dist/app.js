const OWNER = "sikosis";
const PANTRY = "umami-pantry";
const ARCHITECTURE = "x86_64";
const REPOSITORY_PATH = `repository/${ARCHITECTURE}/current`;
const REPOSITORY_URL = `https://raw.githubusercontent.com/${OWNER}/${PANTRY}/main/${REPOSITORY_PATH}`;
const API = "https://api.github.com";
const CONTROL_FILES = ["repo.info", "repo", "repo.sha256"];

const state = {
	items: [],
	controlFiles: []
};

const elements = Object.fromEntries([...document.querySelectorAll("[id]")]
	.map(element => [element.getAttribute("id"), element]));

function escapeHtml(value) {
	return String(value ?? "").replace(/[&<>'"]/g, character => ({
		"&": "&amp;", "<": "&lt;", ">": "&gt;", "'": "&#39;", '"': "&quot;"
	})[character]);
}

async function github(path) {
	const response = await fetch(`${API}${path}`, {
		headers: { Accept: "application/vnd.github+json", "X-GitHub-Api-Version": "2022-11-28" }
	});
	if (response.status === 404)
		return null;
	const value = await response.json().catch(() => ({}));
	if (!response.ok)
		throw new Error(value.message || `GitHub returned ${response.status}`);
	return value;
}

function showNotice(message, error = false) {
	elements.notice.textContent = message;
	elements.notice.classList.remove("hidden", "notice-error");
	if (error)
		elements.notice.classList.add("notice-error");
}

function hideNotice() {
	elements.notice.classList.add("hidden");
}

function packageAssets(releases) {
	const assets = new Map();
	for (const release of releases) {
		if (release.draft)
			continue;
		for (const asset of release.assets || []) {
			if (!asset.name.endsWith(".hpkg") || !asset.name.includes(`-${ARCHITECTURE}.hpkg`))
				continue;
			if (!assets.has(asset.name))
				assets.set(asset.name, { asset, release });
		}
	}
	return [...assets.values()];
}

function packageName(filename) {
	const match = filename.match(/^(.+?)-\d/);
	return match ? match[1] : filename.replace(/\.hpkg$/, "");
}

async function loadInventory() {
	hideNotice();
	elements.loading.classList.remove("hidden");
	elements.inventory.innerHTML = "";
	try {
		const [releases, publishedFiles, ...controls] = await Promise.all([
			github(`/repos/${OWNER}/${PANTRY}/releases?per_page=100`),
			github(`/repos/${OWNER}/${PANTRY}/contents/${REPOSITORY_PATH}/packages`),
			...CONTROL_FILES.map(file => github(`/repos/${OWNER}/${PANTRY}/contents/${REPOSITORY_PATH}/${file}`))
		]);
		const published = new Set((publishedFiles || []).filter(file => file.type === "file").map(file => file.name));
		state.items = packageAssets(releases || []).map(item => ({
			...item,
			name: packageName(item.asset.name),
			status: published.has(item.asset.name) ? "published" : "waiting"
		}));
		state.controlFiles = CONTROL_FILES.map((name, index) => ({ name, online: Boolean(controls[index]) }));
		render();
	} catch (error) {
		showNotice(`Could not audit the repository: ${error.message}`, true);
	} finally {
		elements.loading.classList.add("hidden");
	}
}

function render() {
	const query = elements.searchInput.value.trim().toLowerCase();
	const filter = elements.statusFilter.value;
	const visible = state.items.filter(item => {
		const haystack = [item.name, item.asset.name, item.release.tag_name].join(" ").toLowerCase();
		return (filter === "all" || item.status === filter) && (!query || haystack.includes(query));
	});
	elements.assetCount.textContent = state.items.length;
	elements.publishedCount.textContent = state.items.filter(item => item.status === "published").length;
	elements.waitingCount.textContent = state.items.filter(item => item.status === "waiting").length;
	elements.controlCount.textContent = `${state.controlFiles.filter(file => file.online).length}/3`;
	elements.controlFiles.innerHTML = state.controlFiles.map(file => `<div class="control-file ${file.online ? "online" : "offline"}"><span></span><code>${file.name}</code><strong>${file.online ? "Online" : "Missing"}</strong></div>`).join("");
	elements.inventory.innerHTML = visible.length
		? visible.map(cardHtml).join("")
		: '<div class="empty">Nothing matches this view.</div>';
}

function cardHtml(item) {
	return `<article class="app-card">
		<div class="card-top"><div><h3>${escapeHtml(item.name)}</h3><p class="app-id">${escapeHtml(item.asset.name)}</p></div><span class="badge badge-${item.status}">${item.status === "published" ? "Published" : "Awaiting import"}</span></div>
		<div class="meta">
			<div class="meta-row"><span>Release</span><strong>${escapeHtml(item.release.tag_name)}</strong></div>
			<div class="meta-row"><span>Size</span><strong>${formatBytes(item.asset.size)}</strong></div>
			<div class="meta-row"><span>Source</span><strong>Pantry release</strong></div>
			<div class="meta-row"><span>Repository</span><strong>${item.status === "published" ? "packages/" : "Not published"}</strong></div>
		</div>
		<p class="card-message">${item.status === "published" ? "Available to Haiku’s native package manager." : "Download this HPKG on Haiku, add it with Umami, then rebuild the index."}</p>
		<div class="card-actions"><a class="button button-secondary" href="${escapeHtml(item.asset.browser_download_url)}">Download HPKG</a><a class="button button-quiet" href="${escapeHtml(item.release.html_url)}" target="_blank" rel="noreferrer">View release</a></div>
	</article>`;
}

function formatBytes(value) {
	if (!Number.isFinite(value) || value < 1024)
		return `${value || 0} B`;
	const units = ["KB", "MB", "GB"];
	let size = value;
	let index = -1;
	do {
		size /= 1024;
		index += 1;
	} while (size >= 1024 && index < units.length - 1);
	return `${size.toFixed(size >= 10 ? 1 : 2)} ${units[index]}`;
}

elements.repositoryUrl.textContent = REPOSITORY_URL;
elements.refreshButton.addEventListener("click", loadInventory);
elements.searchInput.addEventListener("input", render);
elements.statusFilter.addEventListener("change", render);
elements.copyUrlButton.addEventListener("click", async () => {
	try {
		await navigator.clipboard.writeText(REPOSITORY_URL);
		showNotice("Repository URL copied.");
	} catch {
		showNotice("Could not copy automatically. Select the repository URL and copy it manually.", true);
	}
});

loadInventory();
