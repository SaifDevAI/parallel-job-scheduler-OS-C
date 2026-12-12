FROM node:24-bookworm
WORKDIR /app
COPY package*.json ./
RUN npm ci
COPY . .
RUN npm run test:c && npm run build -- --nodedir=/usr/local && npm test && npm run test:estimates
ENV HOST=0.0.0.0
EXPOSE 3000
CMD ["npm", "start"]
