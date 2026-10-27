const { instance } = require('@viz-js/viz');
const fs = require('fs');
const path = require('path');

const dotFile = process.argv[2] || 'd:/Project/Mircomouse/docs/slides_export/slide6_functional_block_diagram.dot';
const svgFile = process.argv[3] || 'd:/Project/Mircomouse/docs/slides_export/slide6_graphviz.svg';

const dotContent = fs.readFileSync(dotFile, 'utf-8');

instance().then(viz => {
    try {
        const svg = viz.renderString(dotContent, { format: 'svg' });
        fs.writeFileSync(svgFile, svg);
        console.log(`Rendered ${dotFile} -> ${svgFile} (${svg.length} bytes)`);
    } catch(err) {
        console.error('Render error:', err);
        process.exit(1);
    }
});
